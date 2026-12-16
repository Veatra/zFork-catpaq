// Browse tab: filesystem browser (FindFirstFileExW) and archive-browse mode
// showing the loaded archive's entries in the same virtual ListView.
#pragma once

#include <windows.h>

#include <memory>
#include <string>
#include <vector>

#include "app.h"

namespace catpaq {

class BrowseView {
public:
    enum class Mode { Filesystem, Archive };

    bool Create(HWND parent, AppState& app);
    HWND Hwnd() const { return hwnd_; }

    Mode CurrentMode() const { return mode_; }

    // Filesystem navigation (also leaves archive-browse mode).
    void ShowDirectory(const std::wstring& dir);

    // Archive-browse mode over the loaded archive listing.
    void ShowArchive(std::shared_ptr<const ArchiveData> data);
    void LeaveArchiveMode();

    void Refresh();
    void Relayout();
    void ApplyDpi();

    // Full path of the selected row (filesystem path or archive entry).
    std::vector<std::wstring> SelectedPaths() const;

private:
    struct Row {
        std::wstring name;
        std::wstring fullPath;
        std::wstring ext;
        std::wstring attrs;
        std::wstring sizeText;
        std::wstring modifiedText;
        std::wstring createdText;
        bool isDir = false;
    };

    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);
    void OnCreate();
    void Layout();
    void PopulateDrives();
    bool LoadFilesystem(const std::wstring& rawDir);
    void RebuildVisible();
    void UpdateHeaderLabels();
    void UpdateModeUi();
    void ActivateRow(int visIndex);
    void ShowContextMenu(int visIndex, POINT pt);
    void HandleContextCommand(int cmd, int visIndex);

    AppState* app_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND drive_ = nullptr;
    HWND path_ = nullptr;
    HWND goBtn_ = nullptr;
    HWND upBtn_ = nullptr;
    HWND refreshBtn_ = nullptr;
    HWND backBtn_ = nullptr;
    HWND filterLabel_ = nullptr;
    HWND filterEdit_ = nullptr;
    HWND info_ = nullptr;
    HWND list_ = nullptr;

    Mode mode_ = Mode::Filesystem;
    std::wstring dir_;
    std::wstring filter_;
    std::shared_ptr<const ArchiveData> archive_;
    std::vector<Row> allRows_;
    std::vector<int> visible_; // indexes into allRows_ (after filter)
    bool updating_ = false;
};

} // namespace catpaq
