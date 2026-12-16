#include "ui/widgets.h"

#include <algorithm>
#include <cstring>

namespace catpaq {

HWND CreateVirtualListView(HWND parent, int id, const std::vector<ListColumn>& cols, UINT dpi) {
    HWND lv = CreateWindowExW(WS_EX_CLIENTEDGE, L"SysListView32", L"",
                              WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_OWNERDATA |
                                  LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
                              0, 0, 100, 100, parent, (HMENU)(INT_PTR)id, nullptr, nullptr);
    if (!lv) return nullptr;

    // Owner-data ListView: header columns still live in the common control.
    DWORD exStyle = LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER;
    SendMessageW(lv, LVM_SETEXTENDEDLISTVIEWSTYLE, exStyle, exStyle);

    for (size_t i = 0; i < cols.size(); ++i) {
        LVCOLUMNW c{};
        c.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT | LVCF_SUBITEM;
        c.fmt = cols[i].format;
        c.cx = std::max(1, MulDiv(cols[i].logicalWidth, (int)dpi, 96));
        c.pszText = const_cast<LPWSTR>(cols[i].title);
        c.iSubItem = (int)i;
        SendMessageW(lv, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&c);
    }
    SendMessageW(lv, LVM_SETITEMCOUNT, 0, LVSICF_NOSCROLL | LVSICF_NOINVALIDATEALL);
    return lv;
}

void ApplyListViewColumns(HWND lv, const int* logicalWidths, int count, UINT dpi) {
    if (!lv || !logicalWidths) return;
    HWND hdr = (HWND)SendMessageW(lv, LVM_GETHEADER, 0, 0);
    const int have = hdr ? (int)SendMessageW(hdr, HDM_GETITEMCOUNT, 0, 0) : 0;
    const int n = std::min(count, have);
    for (int i = 0; i < n; ++i) {
        const int w = std::max(1, MulDiv(logicalWidths[i], (int)dpi, 96));
        SendMessageW(lv, LVM_SETCOLUMNWIDTH, (WPARAM)i, (LPARAM)w);
    }
}

void CaptureListViewColumns(HWND lv, int* logicalWidths, int count, UINT dpi) {
    if (!lv || !logicalWidths) return;
    for (int i = 0; i < count; ++i) {
        const int w = (int)SendMessageW(lv, LVM_GETCOLUMNWIDTH, (WPARAM)i, 0);
        if (w > 0) logicalWidths[i] = std::max(20, MulDiv(w, 96, (int)dpi));
    }
}

void SetVirtualRowCount(HWND lv, int count) {
    if (!lv) return;
    if (count < 0) count = 0;
    SendMessageW(lv, LVM_SETITEMCOUNT, (WPARAM)count, LVSICF_NOSCROLL | LVSICF_NOINVALIDATEALL);
    InvalidateRect(lv, nullptr, FALSE);
}

int SelectedListIndex(HWND lv) {
    if (!lv) return -1;
    return (int)SendMessageW(lv, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
}

std::vector<int> SelectedListIndices(HWND lv) {
    std::vector<int> indices;
    if (!lv) return indices;
    int index = -1;
    while ((index = (int)SendMessageW(lv, LVM_GETNEXTITEM, (WPARAM)index, LVNI_SELECTED)) >= 0) {
        indices.push_back(index);
    }
    return indices;
}

void SelectAllListItems(HWND lv) {
    if (!lv) return;
    const int count = (int)SendMessageW(lv, LVM_GETITEMCOUNT, 0, 0);
    if (count <= 0) return;
    LVITEMW it{};
    it.mask = LVIF_STATE;
    it.state = LVIS_SELECTED;
    it.stateMask = LVIS_SELECTED;
    SendMessageW(lv, LVM_SETITEMSTATE, (WPARAM)-1, (LPARAM)&it);
}

bool HandleListKeyDown(HWND lv, const NMLVKEYDOWN* key) {
    if (!lv || !key) return false;
    if (key->wVKey != 'A') return false;
    if ((GetKeyState(VK_CONTROL) & 0x8000) == 0) return false;
    SelectAllListItems(lv);
    return true;
}

void SetCellText(NMLVDISPINFOW* di, const std::wstring& text) {
    if (!di) return;
    LVITEMW& item = di->item;
    // On input, pszText may be LPSTR_TEXTCALLBACKW (-1) and cchTextMax 0/garbage.
    if (!item.pszText || item.pszText == LPSTR_TEXTCALLBACKW) return;
    if (item.cchTextMax <= 0) return;
    const size_t cap = (size_t)item.cchTextMax;
    if (text.empty()) {
        item.pszText[0] = L'\0';
        return;
    }
    const size_t n = std::min(text.size(), cap - 1);
    memcpy(item.pszText, text.data(), n * sizeof(wchar_t));
    item.pszText[n] = L'\0';
}

std::wstring GetControlText(HWND hwnd) {
    if (!hwnd) return L"";
    const int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return L"";
    std::wstring s((size_t)len + 1, L'\0');
    const int got = GetWindowTextW(hwnd, &s[0], len + 1);
    if (got <= 0) return L"";
    s.resize((size_t)got);
    return s;
}

void SetControlText(HWND hwnd, const std::wstring& text) {
    if (hwnd) SetWindowTextW(hwnd, text.c_str());
}

bool EnsureWindowClass(const wchar_t* name, WNDPROC proc, HINSTANCE inst) {
    if (!name || !proc || !inst) return false;
    WNDCLASSEXW wc{};
    if (GetClassInfoExW(inst, name, &wc)) return true;
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = name;
    if (RegisterClassExW(&wc)) return true;
    return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

HFONT CreateAppFont(const std::wstring& face, int pointSize, UINT dpi, bool bold) {
    if (pointSize < 6) pointSize = 6;
    if (pointSize > 72) pointSize = 72;
    const int height = -MulDiv(pointSize, (int)dpi, 72);
    return CreateFontW(height, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, face.c_str());
}

void SetFontToChildren(HWND parent, HFONT font) {
    if (!font) return;
    EnumChildWindows(parent, [](HWND child, LPARAM lp) -> BOOL {
        SendMessageW(child, WM_SETFONT, (WPARAM)lp, TRUE);
        return TRUE;
    }, (LPARAM)font);
}

void DeferMoveWindows(HWND parent, const WindowMove* moves, int count) {
    if (!parent || !moves || count <= 0) return;

    bool deferred = false;
    HDWP dwp = BeginDeferWindowPos(count);
    if (dwp) {
        deferred = true;
        for (int i = 0; i < count; ++i) {
            const WindowMove& m = moves[i];
            if (!m.hwnd) continue;
            // SWP_NOCOPYBITS: never blit the control's old pixels to its new
            // position (that is what leaves half-erased button captions).
            dwp = DeferWindowPos(dwp, m.hwnd, nullptr, m.x, m.y, m.cx, m.cy,
                                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
            if (!dwp) {
                deferred = false;
                break;
            }
        }
        if (deferred) EndDeferWindowPos(dwp);
    }

    if (!deferred) {
        for (int i = 0; i < count; ++i) {
            const WindowMove& m = moves[i];
            if (!m.hwnd) continue;
            MoveWindow(m.hwnd, m.x, m.y, m.cx, m.cy, TRUE);
        }
    }

    // Erase + repaint everything that is not a child window: this clears the
    // pixels left behind by controls that shrank or moved, and RDW_ALLCHILDREN
    // makes every control redraw itself at its final position.
    RedrawWindow(parent, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

} // namespace catpaq
