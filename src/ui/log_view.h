// Log tab: global progress bar + append-only read-only log view.
#pragma once

#include <windows.h>

#include <string>

#include "app.h"

namespace catpaq {

class LogView {
public:
    bool Create(HWND parent, AppState& app);
    HWND Hwnd() const { return hwnd_; }

    void Append(const std::wstring& line);
    void Clear();
    void SetProgress(int percent); // 0..100, -1 resets to 0
    void Relayout();

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);
    void OnCreate();
    void Layout();

    AppState* app_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND progress_ = nullptr;
    HWND edit_ = nullptr;
};

} // namespace catpaq
