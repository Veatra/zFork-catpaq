// Small Win32 control helpers shared by the UI views.
#pragma once

#include <windows.h>
#include <commctrl.h>

#include <string>
#include <vector>

namespace catpaq {

struct ListColumn {
    const wchar_t* title;
    int logicalWidth; // pixels at 96 DPI
    int format;       // LVCFMT_*
};

// One entry of a batched layout pass (see DeferMoveWindows).
struct WindowMove {
    HWND hwnd;
    int x, y, cx, cy;
};

// Moves a set of child windows in one atomic pass (BeginDeferWindowPos), so
// no control is ever painted over the old position of another one, then
// repaints the uncovered parent area (with WS_CLIPCHILDREN this only touches
// the gaps, which is what removes "Ref esh"-style stale pixels after resizes).
void DeferMoveWindows(HWND parent, const WindowMove* moves, int count);

// Creates a virtual (LVS_OWNERDATA) report-mode ListView. Rows are provided by
// the parent through WM_NOTIFY / LVN_GETDISPINFOW.
HWND CreateVirtualListView(HWND parent, int id, const std::vector<ListColumn>& cols, UINT dpi);

// (Re)applies logical column widths, scaled to dpi (used on creation and on
// WM_DPICHANGED).
void ApplyListViewColumns(HWND lv, const int* logicalWidths, int count, UINT dpi);

// Reads current column widths and converts them back to logical (96 DPI) pixels.
void CaptureListViewColumns(HWND lv, int* logicalWidths, int count, UINT dpi);

void SetVirtualRowCount(HWND lv, int count);
int  SelectedListIndex(HWND lv); // -1 when nothing is selected
// All selected item indexes, in ascending order.
std::vector<int> SelectedListIndices(HWND lv);
// Selects every item in the ListView (Ctrl+A).
void SelectAllListItems(HWND lv);
// Handles the Ctrl+A key in a ListView LVN_KEYDOWN notification. Returns true
// when the key was consumed.
bool HandleListKeyDown(HWND lv, const NMLVKEYDOWN* key);

// Safely copies text into a LVN_GETDISPINFOW cell. Bounds-checks the item
// index, buffer pointer and length; never trusts caller-provided sizes.
void SetCellText(NMLVDISPINFOW* di, const std::wstring& text);

std::wstring GetControlText(HWND hwnd);
void SetControlText(HWND hwnd, const std::wstring& text);

// Registers a view container class once (idempotent). The class has no
// background erase flicker concerns and uses the dialog face colour.
bool EnsureWindowClass(const wchar_t* name, WNDPROC proc, HINSTANCE inst);

HFONT CreateAppFont(const std::wstring& face, int pointSize, UINT dpi, bool bold = false);
void SetFontToChildren(HWND parent, HFONT font);

} // namespace catpaq
