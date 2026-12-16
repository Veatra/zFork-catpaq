#include "ui/log_view.h"

#include "resource.h"
#include "ui/widgets.h"

namespace catpaq {

namespace {
constexpr size_t kMaxLogChars = 600000; // trim threshold (EM_SETLIMITTEXT is 1,000,000)
constexpr const wchar_t* kLogViewClass = L"CatpaqLogView";
} // namespace

bool LogView::Create(HWND parent, AppState& app) {
    app_ = &app;
    if (!EnsureWindowClass(kLogViewClass, WndProc, app.hInstance)) return false;
    hwnd_ = CreateWindowExW(0, kLogViewClass, L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 100, 100, parent, nullptr,
                            app.hInstance, this);
    return hwnd_ != nullptr;
}

void LogView::OnCreate() {
    progress_ = CreateWindowExW(0, L"msctls_progress32", L"", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, hwnd_,
                                (HMENU)(INT_PTR)IDC_LOG_PROGRESS, app_->hInstance, nullptr);
    edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | ES_MULTILINE | ES_READONLY |
                                ES_AUTOVSCROLL | ES_LEFT,
                            0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_LOG_EDIT, app_->hInstance, nullptr);
    if (edit_) {
        SendMessageW(edit_, EM_SETLIMITTEXT, (WPARAM)1000000, 0);
        SendMessageW(edit_, EM_SETREADONLY, TRUE, 0);
    }
    if (progress_) {
        SendMessageW(progress_, PBM_SETRANGE32, 0, 100);
        SendMessageW(progress_, PBM_SETPOS, 0, 0);
    }
}

void LogView::Layout() {
    if (!hwnd_) return;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int m = app_->Scale(8);
    const int barH = app_->Scale(16);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (progress_) MoveWindow(progress_, m, m, w - 2 * m, barH, TRUE);
    const int top = m + barH + app_->Scale(6);
    if (edit_) MoveWindow(edit_, m, top, w - 2 * m, (h - top - m > 0) ? h - top - m : 0, TRUE);
}

void LogView::Append(const std::wstring& line) {
    if (!edit_) return;
    const int len = GetWindowTextLengthW(edit_);
    if ((size_t)len > kMaxLogChars) {
        // Drop the oldest half to keep the edit control responsive.
        SendMessageW(edit_, EM_SETSEL, 0, (LPARAM)(len / 2));
        SendMessageW(edit_, EM_REPLACESEL, FALSE, (LPARAM)L"");
    }
    const int cur = GetWindowTextLengthW(edit_);
    SendMessageW(edit_, EM_SETSEL, (WPARAM)cur, (LPARAM)cur);
    std::wstring out = line;
    out += L"\r\n";
    SendMessageW(edit_, EM_REPLACESEL, FALSE, (LPARAM)out.c_str());
    const int end = GetWindowTextLengthW(edit_);
    SendMessageW(edit_, EM_SETSEL, (WPARAM)end, (LPARAM)end);
    SendMessageW(edit_, EM_SCROLLCARET, 0, 0);
}

void LogView::Clear() {
    if (edit_) SetWindowTextW(edit_, L"");
}

void LogView::SetProgress(int percent) {
    if (!progress_) return;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    SendMessageW(progress_, PBM_SETPOS, (WPARAM)percent, 0);
}

void LogView::Relayout() {
    Layout();
}

LRESULT CALLBACK LogView::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
    }
    auto* self = reinterpret_cast<LogView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);
    return self->HandleMessage(hwnd, msg, wParam, lParam);
}

LRESULT LogView::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            hwnd_ = hwnd;
            OnCreate();
            return 0;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT: {
            // Keep the read-only edit on the standard window background.
            HDC dc = (HDC)wParam;
            SetBkColor(dc, GetSysColor(COLOR_WINDOW));
            return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace catpaq
