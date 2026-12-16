#include "ui/settings_view.h"

#include <commdlg.h>

#include "resource.h"
#include "ui/widgets.h"

namespace catpaq {

namespace {
constexpr const wchar_t* kSettingsClass = L"CatpaqSettingsView";
} // namespace

bool SettingsView::Create(HWND parent, AppState& app) {
    app_ = &app;
    if (!EnsureWindowClass(kSettingsClass, WndProc, app.hInstance)) return false;
    hwnd_ = CreateWindowExW(0, kSettingsClass, L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 100, 100, parent, nullptr,
                            app.hInstance, this);
    return hwnd_ != nullptr;
}

void SettingsView::OnCreate() {
    HINSTANCE hi = app_->hInstance;
    auto makeStatic = [&](const wchar_t* text, int id) {
        return CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 10, 10, hwnd_,
                               (HMENU)(INT_PTR)id, hi, nullptr);
    };
    auto makeButton = [&](const wchar_t* text, int id) {
        return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, 0, 10, 10,
                               hwnd_, (HMENU)(INT_PTR)id, hi, nullptr);
    };

    header_ = makeStatic(L"Settings are stored in catpaq.ini next to catpaq.exe.", IDC_SET_HEADER);

    assocBtn_ = makeButton(L"Register .zpaq / .franzen file associations...", IDC_SET_ASSOC);

    fontLabel_ = makeStatic(L"Interface font:", IDC_SET_FONT_LABEL);
    fontInfo_ = makeStatic(L"", IDC_SET_FONTINFO);
    fontBtn_ = makeButton(L"Choose font...", IDC_SET_FONT);

    zoomLabel_ = makeStatic(L"Zoom:", IDC_SET_ZOOM_LABEL);
    zoomTrack_ = CreateWindowExW(0, L"msctls_trackbar32", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_AUTOTICKS | TBS_HORZ,
                                 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_SET_ZOOM, hi, nullptr);
    zoomValue_ = makeStatic(L"100%", IDC_SET_ZOOM_VALUE);

    langLabel_ = makeStatic(L"Language:", IDC_SET_LANG_LABEL);
    langCombo_ = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                                 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_SET_LANG, hi, nullptr);
    if (langCombo_) {
        SendMessageW(langCombo_, CB_ADDSTRING, 0, (LPARAM)L"English");
        SendMessageW(langCombo_, CB_SETCURSEL, 0, 0);
    }

    debugCheck_ = CreateWindowExW(0, L"BUTTON", L"Enable debug logging (reserved for later phases)",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 0, 0, 10, 10, hwnd_,
                                  (HMENU)(INT_PTR)IDC_SET_DEBUG, hi, nullptr);
    saveBtn_ = makeButton(L"Save settings now", IDC_SET_SAVE);

    SyncFromSettings();
}

void SettingsView::SyncFromSettings() {
    if (!app_) return;
    const Settings& s = app_->settings;
    if (zoomTrack_) {
        SendMessageW(zoomTrack_, TBM_SETRANGE, TRUE, MAKELPARAM(100, 200));
        SendMessageW(zoomTrack_, TBM_SETTICFREQ, 10, 0);
        SendMessageW(zoomTrack_, TBM_SETPOS, TRUE, (LPARAM)s.zoom);
    }
    if (debugCheck_) {
        SendMessageW(debugCheck_, BM_SETCHECK, s.debugLog ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    UpdateZoomLabel();
    UpdateFontInfo();
}

void SettingsView::UpdateZoomLabel() {
    if (!app_ || !zoomValue_) return;
    wchar_t buf[32];
    swprintf(buf, 32, L"%d%%", app_->settings.zoom);
    SetControlText(zoomValue_, buf);
}

void SettingsView::UpdateFontInfo() {
    if (!app_ || !fontInfo_) return;
    wchar_t buf[160];
    swprintf(buf, 160, L"%ls, %d pt", app_->settings.fontFace.c_str(), app_->settings.fontPt);
    SetControlText(fontInfo_, buf);
}

void SettingsView::OnZoomChanged() {
    if (!app_ || !zoomTrack_) return;
    int pos = (int)SendMessageW(zoomTrack_, TBM_GETPOS, 0, 0);
    pos = ((pos + 2) / 5) * 5; // snap to 5%
    if (pos < 100) pos = 100;
    if (pos > 200) pos = 200;
    if (pos == app_->settings.zoom) {
        UpdateZoomLabel();
        return;
    }
    app_->settings.zoom = pos;
    UpdateZoomLabel();
    if (app_->applyFontAndLayout) app_->applyFontAndLayout();
}

void SettingsView::OnChooseFont() {
    if (!app_ || !hwnd_) return;
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(app_->settings.fontPt, (int)app_->dpi, 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy(lf.lfFaceName, app_->settings.fontFace.c_str(), LF_FACESIZE - 1);
    CHOOSEFONTW cf{};
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner = hwnd_;
    cf.lpLogFont = &lf;
    cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOSCRIPTSEL;
    if (!ChooseFontW(&cf)) return;
    app_->settings.fontFace = lf.lfFaceName;
    int pt = (cf.iPointSize > 0) ? (cf.iPointSize / 10) : MulDiv(-lf.lfHeight, 72, (int)app_->dpi);
    if (pt < 6) pt = 6;
    if (pt > 36) pt = 36;
    app_->settings.fontPt = pt;
    UpdateFontInfo();
    if (app_->applyFontAndLayout) app_->applyFontAndLayout();
    app_->Log(L"Font changed to " + app_->settings.fontFace + L", " + std::to_wstring(pt) + L" pt.");
}

void SettingsView::OnAssociations() {
    if (!app_) return;
    MessageBoxW(hwnd_,
                L"File association registration is not implemented yet (deferred to a later phase).\n"
                L"(The original Catpaq writes HKEY_CLASSES_ROOT\\.zpaq and .franzen entries; this will be\n"
                L"ported behind a confirmation prompt in a later phase.)",
                L"Catpaq - File associations", MB_OK | MB_ICONINFORMATION);
    app_->Log(L"File associations: not implemented yet (deferred to a later phase).", kSevWarn);
}

void SettingsView::Layout() {
    if (!hwnd_ || !app_) return;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int w = rc.right - rc.left;
    const int m = app_->Scale(20);
    const int rowH = app_->Scale(24);
    const int gap = app_->Scale(10);
    const int btnH = app_->Scale(28);
    const int trackH = app_->Scale(32);
    const int usable = (w - 2 * m > app_->Scale(200)) ? (w - 2 * m) : app_->Scale(200);
    int y = m;

    if (header_) {
        MoveWindow(header_, m, y, usable, app_->Scale(20), TRUE);
        y += app_->Scale(30);
    }
    if (assocBtn_) {
        MoveWindow(assocBtn_, m, y, app_->Scale(320), btnH, TRUE);
        y += btnH + gap + app_->Scale(8);
    }
    if (fontLabel_) {
        MoveWindow(fontLabel_, m, y, app_->Scale(130), rowH, TRUE);
        if (fontInfo_) MoveWindow(fontInfo_, m + app_->Scale(140), y, app_->Scale(260), rowH, TRUE);
        if (fontBtn_) MoveWindow(fontBtn_, m + app_->Scale(410), y, app_->Scale(140), btnH, TRUE);
        y += btnH + gap;
    }
    if (zoomLabel_) {
        MoveWindow(zoomLabel_, m, y, app_->Scale(90), rowH, TRUE);
        const int trackX = m + app_->Scale(100);
        const int trackW = app_->Scale(240);
        if (zoomTrack_) MoveWindow(zoomTrack_, trackX, y, trackW, trackH, TRUE);
        if (zoomValue_) MoveWindow(zoomValue_, trackX + trackW + app_->Scale(8), y + app_->Scale(4), app_->Scale(60), rowH, TRUE);
        y += trackH + gap;
    }
    if (langLabel_) {
        MoveWindow(langLabel_, m, y, app_->Scale(90), rowH, TRUE);
        if (langCombo_) MoveWindow(langCombo_, m + app_->Scale(100), y, app_->Scale(180), app_->Scale(200), TRUE);
        y += app_->Scale(30) + gap;
    }
    if (debugCheck_) {
        MoveWindow(debugCheck_, m, y, usable, rowH, TRUE);
        y += rowH + gap;
    }
    if (saveBtn_) {
        MoveWindow(saveBtn_, m, y, app_->Scale(160), btnH, TRUE);
    }
}

void SettingsView::Relayout() {
    Layout();
}

LRESULT CALLBACK SettingsView::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
    }
    auto* self = reinterpret_cast<SettingsView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);
    return self->HandleMessage(hwnd, msg, wParam, lParam);
}

LRESULT SettingsView::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            hwnd_ = hwnd;
            OnCreate();
            return 0;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_HSCROLL:
            if ((HWND)lParam == zoomTrack_) {
                OnZoomChanged();
                return 0;
            }
            break;
        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            const int code = HIWORD(wParam);
            if (code == BN_CLICKED) {
                switch (id) {
                    case IDC_SET_ASSOC: OnAssociations(); return 0;
                    case IDC_SET_FONT: OnChooseFont(); return 0;
                    case IDC_SET_SAVE:
                        if (app_) {
                            app_->settings.Save();
                            app_->Log(L"Settings saved to " + app_->settings.iniPath);
                            app_->Status(L"Settings saved.");
                        }
                        return 0;
                    case IDC_SET_DEBUG:
                        if (app_ && debugCheck_) {
                            app_->settings.debugLog =
                                SendMessageW(debugCheck_, BM_GETCHECK, 0, 0) == BST_CHECKED;
                        }
                        return 0;
                    default: break;
                }
            }
            break;
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace catpaq
