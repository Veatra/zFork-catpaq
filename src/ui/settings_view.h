// Settings tab: font, zoom, language, associations and debug toggles.
// All values persist to catpaq.ini through Settings.
#pragma once

#include <windows.h>

#include "app.h"

namespace catpaq {

class SettingsView {
public:
    bool Create(HWND parent, AppState& app);
    HWND Hwnd() const { return hwnd_; }
    void Relayout();
    void SyncFromSettings(); // refresh control values after settings changed

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);
    void OnCreate();
    void Layout();
    void OnChooseFont();
    void OnZoomChanged();
    void UpdateZoomLabel();
    void UpdateFontInfo();
    void OnAssociations();

    AppState* app_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND header_ = nullptr;
    HWND assocBtn_ = nullptr;
    HWND fontLabel_ = nullptr;
    HWND fontInfo_ = nullptr;
    HWND fontBtn_ = nullptr;
    HWND zoomLabel_ = nullptr;
    HWND zoomTrack_ = nullptr;
    HWND zoomValue_ = nullptr;
    HWND langLabel_ = nullptr;
    HWND langCombo_ = nullptr;
    HWND debugCheck_ = nullptr;
    HWND saveBtn_ = nullptr;
};

} // namespace catpaq
