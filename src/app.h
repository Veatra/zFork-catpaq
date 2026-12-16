// Shared application state passed to every view. The UI threads owns it; the
// backend only ever sees the notify HWND and posts heap-allocated events.
#pragma once

#include <windows.h>

#include <functional>
#include <memory>
#include <string>

#include "core/archive_backend.h"
#include "core/archive_types.h"
#include "core/settings.h"

namespace catpaq {

struct AppState {
    HINSTANCE hInstance = nullptr;
    UINT dpi = 96;

    Settings settings;

    std::unique_ptr<IArchiveBackend> backend;
    bool backendAvailable = false; // zpaqfranz.exe located

    std::shared_ptr<const ArchiveData> archive; // loaded listing (nullptr = none)
    std::wstring archivePath;                   // path being loaded / loaded
    std::wstring currentDir;                    // filesystem directory shown by Browse
    bool busy = false;                          // a backend operation is running

    // Hooks installed by the main window.
    std::function<void(const std::wstring&, int)> log;           // Log tab
    std::function<void(const std::wstring&)> status;             // status bar part 0
    std::function<void()> commandsChanged;                       // refresh menu/toolbar state
    std::function<void()> applyFontAndLayout;                    // settings changed fonts/zoom
    std::function<void(const std::wstring&)> requestOpenArchive; // Browse double-click on .zpaq

    int Scale(int px) const { return MulDiv(px, (int)dpi, 96); }

    void Log(const std::wstring& text, int sev = kSevInfo) const {
        if (log) log(text, sev);
    }
    void Status(const std::wstring& text) const {
        if (status) status(text);
    }
    void CommandsChanged() const {
        if (commandsChanged) commandsChanged();
    }
};

} // namespace catpaq
