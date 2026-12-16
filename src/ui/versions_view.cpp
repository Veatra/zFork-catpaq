#include "ui/versions_view.h"

#include <algorithm>
#include <climits>

#include "core/archive_utils.h"
#include "resource.h"
#include "ui/widgets.h"

namespace catpaq {

namespace {
constexpr const wchar_t* kVersionsClass = L"CatpaqVersionsView";
} // namespace

bool VersionsView::Create(HWND parent, AppState& app) {
    app_ = &app;
    showAll_ = app.settings.showAllVersions;
    if (!EnsureWindowClass(kVersionsClass, WndProc, app.hInstance)) return false;
    hwnd_ = CreateWindowExW(0, kVersionsClass, L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 100, 100, parent, nullptr,
                            app.hInstance, this);
    if (!hwnd_) return false;
    // Initial (empty) state.
    SetArchive(nullptr);
    return true;
}

void VersionsView::OnCreate() {
    HINSTANCE hi = app_->hInstance;
    info_ = CreateWindowExW(0, L"STATIC", L"No archive loaded", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS,
                            0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_VER_INFO, hi, nullptr);
    filterLabel_ = CreateWindowExW(0, L"STATIC", L"Filter:", WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 10, 10, hwnd_,
                                   (HMENU)(INT_PTR)IDC_VER_FILTER_LABEL, hi, nullptr);
    filterEdit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                              0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_VER_FILTER, hi, nullptr);
    showAllBtn_ = CreateWindowExW(0, L"BUTTON", L"Show ALL versions", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                  0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_VER_SHOWALL, hi, nullptr);
    if (showAllBtn_) SendMessageW(showAllBtn_, BM_SETCHECK, showAll_ ? BST_CHECKED : BST_UNCHECKED, 0);

    const ListColumn cols[5] = {
        {L"File Name", app_->settings.versionColW[0], LVCFMT_LEFT},
        {L"Version", app_->settings.versionColW[1], LVCFMT_RIGHT},
        {L"Date", app_->settings.versionColW[2], LVCFMT_LEFT},
        {L"Time", app_->settings.versionColW[3], LVCFMT_LEFT},
        {L"Size", app_->settings.versionColW[4], LVCFMT_RIGHT},
    };
    list_ = CreateVirtualListView(hwnd_, IDC_VER_LIST, std::vector<ListColumn>(cols, cols + 5), app_->dpi);

    track_ = CreateWindowExW(0, L"msctls_trackbar32", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_AUTOTICKS | TBS_HORZ,
                             0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_VER_TRACKBAR, hi, nullptr);
    trackLabel_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS, 0, 0,
                                  10, 10, hwnd_, (HMENU)(INT_PTR)IDC_VER_TRACKLABEL, hi, nullptr);
    if (track_) SendMessageW(track_, TBM_SETRANGE, TRUE, MAKELPARAM(0, 0));
}

void VersionsView::Layout() {
    if (!hwnd_ || !app_) return;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int cw = rc.right - rc.left;
    const int ch = rc.bottom - rc.top;
    if (cw <= 0 || ch <= 0) return;
    const int m = app_->Scale(8);
    const int rowH = app_->Scale(22);
    const int infoH = app_->Scale(20);

    const int yInfo = m;
    const int yFilter = yInfo + infoH + app_->Scale(4);
    const int labelW = app_->Scale(42);
    const int showW = app_->Scale(150);
    const int showX = cw - m - showW;
    const int filterX = m + labelW;
    int filterW = showX - app_->Scale(8) - filterX;
    if (filterW < 0) filterW = 0;

    const int yList = yFilter + rowH + app_->Scale(6);
    const int bottomH = app_->Scale(40);
    int listH = ch - bottomH - yList;
    if (listH < 0) listH = 0;

    const int yBottom = ch - bottomH + app_->Scale(4);
    const int trackLabelW = app_->Scale(300);
    const int trackW = cw - 2 * m - trackLabelW - app_->Scale(8);
    const int trackFinalW = trackW > app_->Scale(120) ? trackW : app_->Scale(120);

    const WindowMove moves[] = {
        {info_,        m,       yInfo,   cw - 2 * m > 0 ? cw - 2 * m : 0, infoH},
        {filterLabel_, m,       yFilter + app_->Scale(3), labelW, rowH},
        {filterEdit_,  filterX, yFilter, filterW, rowH},
        {showAllBtn_,  showX,   yFilter, showW,   rowH},
        {list_,        m,       yList,   cw - 2 * m > 0 ? cw - 2 * m : 0, listH},
        {track_,       m,       yBottom, trackFinalW, app_->Scale(32)},
        {trackLabel_,  m + trackFinalW + app_->Scale(8), yBottom + app_->Scale(6),
                       trackLabelW > 0 ? trackLabelW : 0, rowH},
    };
    DeferMoveWindows(hwnd_, moves, (int)(sizeof(moves) / sizeof(moves[0])));
}

void VersionsView::ApplyDpi() {
    if (!app_) return;
    ApplyListViewColumns(list_, app_->settings.versionColW, Settings::kVersionCols, app_->dpi);
    Layout();
}

void VersionsView::Relayout() {
    Layout();
}

void VersionsView::SetArchive(std::shared_ptr<const ArchiveData> data) {
    updating_ = true;
    data_ = std::move(data);
    filter_.clear();
    if (filterEdit_) SetWindowTextW(filterEdit_, L"");
    updating_ = false;

    trackPos_ = 0;
    RebuildTrackbar();
    Rebuild();
}

void VersionsView::SetShowAll(bool on) {
    if (showAll_ == on) {
        if (showAllBtn_) SendMessageW(showAllBtn_, BM_SETCHECK, showAll_ ? BST_CHECKED : BST_UNCHECKED, 0);
        return;
    }
    showAll_ = on;
    if (app_) app_->settings.showAllVersions = on;
    updating_ = true;
    if (showAllBtn_) SendMessageW(showAllBtn_, BM_SETCHECK, showAll_ ? BST_CHECKED : BST_UNCHECKED, 0);
    updating_ = false;
    if (track_) EnableWindow(track_, !showAll_ && HasTrackbarVersions());
    Rebuild();
}

void VersionsView::Refresh() {
    Rebuild();
}

void VersionsView::RebuildTrackbar() {
    tbVersions_.clear();
    if (data_) {
        for (const auto& g : data_->versions) tbVersions_.push_back(g.n);
    }
    const int n = (int)tbVersions_.size();
    if (n > 0) {
        // Default: newest global version (end of the trackbar).
        if (trackPos_ < 0 || trackPos_ >= n) trackPos_ = n - 1;
    } else {
        trackPos_ = 0;
    }
    if (track_) {
        SendMessageW(track_, TBM_SETRANGE, TRUE, MAKELPARAM(0, n > 0 ? n - 1 : 0));
        SendMessageW(track_, TBM_SETTICFREQ, (WPARAM)(n > 0 ? std::max(1, n / 40) : 1), 0);
        SendMessageW(track_, TBM_SETPOS, TRUE, (LPARAM)trackPos_);
        EnableWindow(track_, n > 0 && !showAll_);
    }
}

int VersionsView::ActiveVersionNumber() const {
    if (tbVersions_.empty()) return INT_MAX;
    int pos = trackPos_;
    if (pos < 0) pos = 0;
    if (pos >= (int)tbVersions_.size()) pos = (int)tbVersions_.size() - 1;
    return tbVersions_[(size_t)pos];
}

bool VersionsView::MatchFilter(const std::wstring& path) const {
    if (filter_.empty()) return true;
    if (filter_[0] == L'=') {
        return EqualsNoCase(path, filter_.substr(1));
    }
    return ContainsNoCase(path, filter_);
}

const FileVersion* VersionsView::VersionAt(const RowRef& r) const {
    if (!data_ || r.entry < 0 || r.entry >= (int)data_->entries.size()) return nullptr;
    const auto& e = data_->entries[(size_t)r.entry];
    if (r.ver < 0 || r.ver >= (int)e.versions.size()) return nullptr;
    return &e.versions[(size_t)r.ver];
}

const std::wstring* VersionsView::PathAt(const RowRef& r) const {
    if (!data_ || r.entry < 0 || r.entry >= (int)data_->entries.size()) return nullptr;
    return &data_->entries[(size_t)r.entry].path;
}

void VersionsView::Rebuild() {
    rows_.clear();
    if (data_) {
        const int activeN = ActiveVersionNumber();
        const auto& entries = data_->entries;
        for (int ei = 0; ei < (int)entries.size(); ++ei) {
            const auto& e = entries[(size_t)ei];
            if (!MatchFilter(e.path)) continue;
            if (showAll_) {
                for (int vi = 0; vi < (int)e.versions.size(); ++vi) {
                    const auto& fv = e.versions[(size_t)vi];
                    if (fv.version >= 1) rows_.push_back({ei, vi});
                }
            } else {
                // Time machine: the newest version of this file that existed
                // at or before the selected global version. If that version is
                // a deletion the file is absent from the snapshot.
                int best = -1;
                int bestVer = -1;
                for (int vi = 0; vi < (int)e.versions.size(); ++vi) {
                    const auto& fv = e.versions[(size_t)vi];
                    if (fv.version >= 1 && fv.version <= activeN && fv.version > bestVer) {
                        best = vi;
                        bestVer = fv.version;
                    }
                }
                if (best < 0) continue;
                if (e.versions[(size_t)best].deleted) continue;
                rows_.push_back({ei, best});
            }
        }
    }
    SetVirtualRowCount(list_, (int)rows_.size());
    UpdateLabels();
}

void VersionsView::UpdateLabels() {
    // Info line
    if (info_) {
        if (!data_) {
            SetControlText(info_, L"No archive loaded - use File > Open Archive...");
        } else {
            wchar_t buf[256];
            swprintf(buf, 256, L"%ls  -  %lld files, %lld versions, %lld records  -  %llu rows shown",
                     FileNameOf(data_->archivePath).c_str(), (long long)data_->countFiles,
                     (long long)data_->countVersions, (long long)data_->countRecs,
                     (unsigned long long)rows_.size());
            SetControlText(info_, buf);
        }
    }
    // Time-machine label
    if (trackLabel_) {
        std::wstring text;
        if (!data_) {
            text = L"";
        } else if (showAll_) {
            text = L"Showing ALL versions";
        } else if (tbVersions_.empty()) {
            text = L"Latest state (no global version index)";
        } else {
            const int pos = std::max(0, std::min(trackPos_, (int)tbVersions_.size() - 1));
            int gvIndex = pos;
            if ((size_t)pos < data_->versions.size()) gvIndex = pos;
            const GlobalVersion& gv = data_->versions[(size_t)std::min(gvIndex, (int)data_->versions.size() - 1)];
            text = L"Version " + std::to_wstring(gv.n) + L"  " + FormatDate14(gv.date) + L"  (" +
                   std::to_wstring(pos + 1) + L"/" + std::to_wstring(tbVersions_.size()) + L")";
        }
        SetControlText(trackLabel_, text);
    }
}

std::vector<std::wstring> VersionsView::SelectedPaths() const {
    std::vector<std::wstring> paths;
    for (int row : SelectedListIndices(list_)) {
        if (row < 0 || row >= (int)rows_.size()) continue;
        const std::wstring* path = PathAt(rows_[(size_t)row]);
        if (!path) continue;
        bool seen = false;
        for (const auto& existing : paths) {
            if (EqualsNoCase(existing, *path)) {
                seen = true;
                break;
            }
        }
        if (!seen) paths.push_back(*path);
    }
    return paths;
}

void VersionsView::ShowContextMenu(int row, POINT pt) {
    if (!app_) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    const bool hasRow = data_ && row >= 0 && row < (int)rows_.size();
    AppendMenuW(menu, MF_STRING | (hasRow ? MF_ENABLED : MF_GRAYED), IDM_CTX_EXTRACT_SELECTED,
                L"Extract this version...");
    AppendMenuW(menu, MF_STRING | (hasRow ? MF_ENABLED : MF_GRAYED), IDM_CTX_EXTRACT_LATEST,
                L"Extract latest version...");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_CTX_TEST, L"Test archive");

    SetForegroundWindow(GetAncestor(hwnd_, GA_ROOT));
    const int cmd = (int)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    if (cmd) HandleContextCommand(cmd, row);
}

void VersionsView::HandleContextCommand(int cmd, int row) {
    if (!app_) return;
    if (cmd == IDM_CTX_TEST) {
        if (app_->requestTest) app_->requestTest({}, false);
        return;
    }
    if (!data_ || row < 0 || row >= (int)rows_.size()) return;
    const RowRef ref = rows_[(size_t)row];
    const FileVersion* fv = VersionAt(ref);
    const std::wstring* path = PathAt(ref);
    if (!fv || !path) return;
    if (cmd == IDM_CTX_EXTRACT_SELECTED || cmd == IDM_CTX_EXTRACT_LATEST) {
        // Collect every selected row (not only the clicked one); when the
        // clicked row is not part of the selection use it alone.
        std::vector<std::wstring> paths;
        auto addPath = [&](int r) {
            if (r < 0 || r >= (int)rows_.size()) return;
            const std::wstring* p = PathAt(rows_[(size_t)r]);
            if (!p) return;
            for (const auto& existing : paths) {
                if (EqualsNoCase(existing, *p)) return;
            }
            paths.push_back(*p);
        };
        const std::vector<int> selected = SelectedListIndices(list_);
        const bool rowSelected = std::find(selected.begin(), selected.end(), row) != selected.end();
        if (rowSelected) {
            for (int r : selected) addPath(r);
        } else {
            addPath(row);
        }
        if (paths.empty()) paths.push_back(*path);
        // -until restores the files as they were at that version; a deletion
        // tombstone has no content, so fall back to the latest version.
        const int until = (cmd == IDM_CTX_EXTRACT_SELECTED && !fv->deleted) ? fv->version : 0;
        if (app_->requestExtract) app_->requestExtract(paths, until);
    }
}

LRESULT CALLBACK VersionsView::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
    }
    auto* self = reinterpret_cast<VersionsView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);
    return self->HandleMessage(hwnd, msg, wParam, lParam);
}

LRESULT VersionsView::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            hwnd_ = hwnd;
            OnCreate();
            return 0;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_HSCROLL:
            if ((HWND)lParam == track_ && track_) {
                const int pos = (int)SendMessageW(track_, TBM_GETPOS, 0, 0);
                if (pos != trackPos_) {
                    trackPos_ = pos;
                    Rebuild();
                } else {
                    UpdateLabels();
                }
                return 0;
            }
            break;
        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            const int code = HIWORD(wParam);
            if (id == IDC_VER_FILTER && code == EN_CHANGE && !updating_) {
                filter_ = GetControlText(filterEdit_);
                Rebuild();
                return 0;
            }
            if (id == IDC_VER_SHOWALL && code == BN_CLICKED) {
                const bool on = SendMessageW(showAllBtn_, BM_GETCHECK, 0, 0) == BST_CHECKED;
                SetShowAll(on);
                return 0;
            }
            break;
        }
        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lParam);
            if (!hdr || hdr->hwndFrom != list_) break;
            if (hdr->code == LVN_GETDISPINFOW) {
                auto* di = reinterpret_cast<NMLVDISPINFOW*>(lParam);
                const int row = di->item.iItem;
                if (row < 0 || row >= (int)rows_.size()) {
                    SetCellText(di, L"");
                    return 0;
                }
                const RowRef ref = rows_[(size_t)row];
                const FileVersion* fv = VersionAt(ref);
                const std::wstring* path = PathAt(ref);
                if (!fv || !path) {
                    SetCellText(di, L"");
                    return 0;
                }
                switch (di->item.iSubItem) {
                    case 0: SetCellText(di, *path); break;
                    case 1: SetCellText(di, fv->deleted ? L"-" : std::to_wstring(fv->version)); break;
                    case 2: {
                        std::wstring d, t;
                        if (SplitDate14(fv->date, d, t)) SetCellText(di, d);
                        else SetCellText(di, fv->deleted ? L"(deleted)" : L"-");
                        break;
                    }
                    case 3: {
                        std::wstring d, t;
                        if (SplitDate14(fv->date, d, t)) SetCellText(di, t);
                        else SetCellText(di, L"");
                        break;
                    }
                    case 4: SetCellText(di, fv->deleted ? L"0 B" : FormatSize(fv->size)); break;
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
                    // Preserve a multi-selection when right-clicking inside it.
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
            if (hdr->code == NM_CUSTOMDRAW) {
                auto* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(lParam);
                if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    const int row = (int)cd->nmcd.dwItemSpec;
                    if (row >= 0 && row < (int)rows_.size()) {
                        const FileVersion* fv = VersionAt(rows_[(size_t)row]);
                        if (fv && fv->deleted) cd->clrText = RGB(192, 0, 0);
                    }
                    return CDRF_NEWFONT;
                }
                return CDRF_DODEFAULT;
            }
            break;
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace catpaq
