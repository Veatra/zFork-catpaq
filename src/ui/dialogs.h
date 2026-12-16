// Small modal helpers (file open, about box, message boxes).
#pragma once

#include <windows.h>

#include <string>

namespace catpaq {

// GetOpenFileNameW wrapper for zpaq / franzen archives.
bool BrowseForArchive(HWND owner, const std::wstring& initialDir, std::wstring& outPath);
void ShowAbout(HWND owner);
void ShowError(HWND owner, const std::wstring& text);

} // namespace catpaq
