// Versions tab: time-machine view over the archive listing.
// Virtual ListView (LVS_OWNERDATA) backed by std::vector<ArchiveEntry>.
#pragma once

#include <windows.h>

#include <memory>
#include <string>
#include <vector>

#include "app.h"

namespace catpaq {

class VersionsView {
public:
    bool Create(HWND parent, AppState& app);
    HWND Hwnd() const { return hwnd_; }

    void SetArchive(std::shared_ptr<const ArchiveData> data);
    bool ShowAll() const { return showAll_; }
    void SetShowAll(bool on);
    void Refresh();
    void Relayout();
    void ApplyDpi();

    // Path of the selected row, if any.
    std::vector<std::wstring> SelectedPaths() const;

private:
    struct RowRef {
        int entry = -1;
        int ver = -1;
    };

    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);
    void OnCreate();
    void Layout();
    void RebuildTrackbar();
    void Rebuild();
    void UpdateLabels();
    void ShowContextMenu(int row, POINT pt);
    void HandleContextCommand(int cmd, int row);
    bool MatchFilter(const std::wstring& path) const;
    const FileVersion* VersionAt(const RowRef& r) const;
    const std::wstring* PathAt(const RowRef& r) const;
    int ActiveVersionNumber() const;
    bool HasTrackbarVersions() const { return !tbVersions_.empty(); }

    AppState* app_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND info_ = nullptr;
    HWND filterLabel_ = nullptr;
    HWND filterEdit_ = nullptr;
    HWND showAllBtn_ = nullptr;
    HWND list_ = nullptr;
    HWND track_ = nullptr;
    HWND trackLabel_ = nullptr;

    std::shared_ptr<const ArchiveData> data_;
    std::vector<RowRef> rows_;
    std::vector<int> tbVersions_; // global version numbers in trackbar order
    std::wstring filter_;
    bool showAll_ = false;
    int trackPos_ = 0;
    bool updating_ = false;
};

} // namespace catpaq
