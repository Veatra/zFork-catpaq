// Persistent UI settings stored in catpaq.ini next to the executable.
#pragma once

#include <windows.h>

#include <string>

namespace catpaq {

struct Settings {
    std::wstring exeDir;
    std::wstring iniPath;

    // Window geometry. winX == -32000 means "not saved yet" (use CW_USEDEFAULT).
    int winX = -32000;
    int winY = -32000;
    int winW = 1220;
    int winH = 800;
    bool maximized = false;

    // Fonts / zoom (fontPt is the 100% zoom base size).
    std::wstring fontFace = L"Segoe UI";
    int fontPt = 9;
    int zoom = 100; // 100..200 (%)

    std::wstring language = L"English";
    bool debugLog = false;

    // Column widths in logical pixels (96 DPI); converted per current DPI.
    static const int kBrowseCols = 6;
    static const int kVersionCols = 5;
    int browseColW[kBrowseCols] = {280, 100, 140, 140, 110, 70};
    int versionColW[kVersionCols] = {420, 70, 110, 100, 100};

    std::wstring lastDir;
    bool showAllVersions = false;

    void InitPaths();
    void Load();
    void Save() const;
};

} // namespace catpaq
