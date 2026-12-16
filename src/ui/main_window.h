// Main application window: menu, toolbar, tab control, status bar, and the
// four tab views. Owns the UI side of the backend event protocol.
#pragma once

#include <windows.h>
#include <commctrl.h>

#include <memory>
#include <string>

#include "app.h"
#include "core/taskbar.h"
#include "ui/browse_view.h"
#include "ui/log_view.h"
#include "ui/settings_view.h"
#include "ui/versions_view.h"

namespace catpaq {

class MainWindow {
public:
    explicit MainWindow(AppState& app);
    ~MainWindow();

    bool Create(int nCmdShow);
    int RunMessageLoop();
    HWND Hwnd() const { return hwnd_; }

    // Opens an archive path (command line / double-click in Browse).
    void OpenArchivePath(const std::wstring& path);

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);

    bool OnCreate();
    void CreateToolbar();
    void CreateStatusBar();
    void CreateTabAndViews();
    void Layout();
    void SelectTab(int index);
    void RebuildFonts();
    void ApplyFontAndLayout();
    void UpdateCommandStates();
    void UpdateStatusParts();
    void SetStatusText(const std::wstring& text);
    void LogLine(const std::wstring& text, int sev);
    void OnCommand(int id, int code);
    void OnBackendEvent(BackendEvent* ev);
    void OnOpenArchive();
    void OpenArchive(const std::wstring& path);
    void CloseArchive();
    void OnExtractRequested(const std::vector<std::wstring>& files, int untilVersion);
    void OnAddRequested(const std::vector<std::wstring>& files);
    void OnTestRequested(const std::vector<std::wstring>& files, bool allVersions);
    std::vector<std::wstring> CurrentSelection() const;
    bool EnsurePasswords(std::wstring& aes, std::wstring& franzen);
    bool BeginOperation(const OpRequest& req, const std::wstring& startStatus);
    void DoAbort();
    void CaptureColumnWidths();
    void SaveWindowState();
    void DrainBackendEvents();

    AppState& app_;
    HWND hwnd_ = nullptr;
    HMENU menu_ = nullptr;
    HACCEL accel_ = nullptr;
    HWND toolbar_ = nullptr;
    HWND status_ = nullptr;
    HWND tab_ = nullptr;
    HFONT font_ = nullptr;
    HICON iconBig_ = nullptr;
    HICON iconSmall_ = nullptr;
    int activeTab_ = 0;
    bool quitting_ = false;
    TaskbarProgress taskbar_;
    std::unique_ptr<BrowseView> browse_;
    std::unique_ptr<VersionsView> versions_;
    std::unique_ptr<LogView> log_;
    std::unique_ptr<SettingsView> settings_;
    std::wstring statusPart0_;
};
} // namespace catpaq
