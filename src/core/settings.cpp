#include "core/settings.h"

#include <vector>

#include "core/archive_utils.h"

namespace catpaq {

namespace {

std::wstring ReadIniString(const std::wstring& ini, const wchar_t* section, const wchar_t* key,
                           const std::wstring& def) {
    std::vector<wchar_t> buf(1024, L'\0');
    for (;;) {
        const DWORD n = GetPrivateProfileStringW(section, key, nullptr, buf.data(), (DWORD)buf.size(), ini.c_str());
        if (n < buf.size() - 1) break;
        buf.resize(buf.size() * 2);
        if (buf.size() > 64 * 1024) break;
    }
    if (buf[0] == L'\0') return def;
    return std::wstring(buf.data());
}

int ReadIniInt(const std::wstring& ini, const wchar_t* section, const wchar_t* key, int def) {
    return (int)GetPrivateProfileIntW(section, key, def, ini.c_str());
}

void WriteIniInt(const std::wstring& ini, const wchar_t* section, const wchar_t* key, int value) {
    wchar_t buf[32];
    swprintf(buf, 32, L"%d", value);
    WritePrivateProfileStringW(section, key, buf, ini.c_str());
}

int ClampInt(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

} // namespace

void Settings::InitPaths() {
    exeDir = GetExeDirectory();
    iniPath = JoinPath(exeDir, L"catpaq.ini");
}

void Settings::Load() {
    const std::wstring& ini = iniPath;
    if (ini.empty()) return;

    winX = ReadIniInt(ini, L"Window", L"X", winX);
    winY = ReadIniInt(ini, L"Window", L"Y", winY);
    winW = ClampInt(ReadIniInt(ini, L"Window", L"Width", winW), 640, 20000);
    winH = ClampInt(ReadIniInt(ini, L"Window", L"Height", winH), 420, 20000);
    maximized = ReadIniInt(ini, L"Window", L"Maximized", maximized ? 1 : 0) != 0;

    // [TreeFont] keeps catpaq's INI naming (Name / Size).
    fontFace = ReadIniString(ini, L"TreeFont", L"Name", fontFace);
    fontPt = ClampInt(ReadIniInt(ini, L"TreeFont", L"Size", fontPt), 6, 36);

    zoom = ClampInt(ReadIniInt(ini, L"UI", L"Zoom", zoom), 100, 200);
    language = ReadIniString(ini, L"UI", L"Language", language);
    debugLog = ReadIniInt(ini, L"UI", L"Debug", debugLog ? 1 : 0) != 0;
    showAllVersions = ReadIniInt(ini, L"UI", L"ShowAllVersions", showAllVersions ? 1 : 0) != 0;
    lastDir = ReadIniString(ini, L"UI", L"LastDir", lastDir);

    for (int i = 0; i < kBrowseCols; ++i) {
        wchar_t key[16];
        swprintf(key, 16, L"Browse%d", i);
        browseColW[i] = ClampInt(ReadIniInt(ini, L"ListColumns", key, browseColW[i]), 20, 4000);
    }
    for (int i = 0; i < kVersionCols; ++i) {
        wchar_t key[16];
        swprintf(key, 16, L"Versions%d", i);
        versionColW[i] = ClampInt(ReadIniInt(ini, L"ListColumns", key, versionColW[i]), 20, 4000);
    }
}

void Settings::Save() const {
    if (iniPath.empty()) return;
    const std::wstring& ini = iniPath;

    // write_ini keeps the file ASCII-safe for the standard profile APIs by
    // using UTF-16 APIs (values are stored as UTF-16 by Windows).
    WriteIniInt(ini, L"Window", L"X", winX);
    WriteIniInt(ini, L"Window", L"Y", winY);
    WriteIniInt(ini, L"Window", L"Width", winW);
    WriteIniInt(ini, L"Window", L"Height", winH);
    WriteIniInt(ini, L"Window", L"Maximized", maximized ? 1 : 0);

    WritePrivateProfileStringW(L"TreeFont", L"Name", fontFace.c_str(), ini.c_str());
    WriteIniInt(ini, L"TreeFont", L"Size", fontPt);

    WriteIniInt(ini, L"UI", L"Zoom", zoom);
    WritePrivateProfileStringW(L"UI", L"Language", language.c_str(), ini.c_str());
    WriteIniInt(ini, L"UI", L"Debug", debugLog ? 1 : 0);
    WriteIniInt(ini, L"UI", L"ShowAllVersions", showAllVersions ? 1 : 0);
    WritePrivateProfileStringW(L"UI", L"LastDir", lastDir.c_str(), ini.c_str());

    for (int i = 0; i < kBrowseCols; ++i) {
        wchar_t key[16];
        swprintf(key, 16, L"Browse%d", i);
        WriteIniInt(ini, L"ListColumns", key, browseColW[i]);
    }
    for (int i = 0; i < kVersionCols; ++i) {
        wchar_t key[16];
        swprintf(key, 16, L"Versions%d", i);
        WriteIniInt(ini, L"ListColumns", key, versionColW[i]);
    }
    WritePrivateProfileStringW(L"Catpaq", L"IniVersion", L"1", ini.c_str());
}

} // namespace catpaq
