// Small modal helpers (file/folder pickers, password prompt, extract options,
// about box, message boxes).
#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace catpaq {

// Options collected by the Extract dialog.
struct ExtractOptions {
    std::wstring destPath;             // -to
    int untilVersion = 0;              // -until (0 = latest)
    bool allVersions = false;          // -all
    std::wstring findText;             // -find
    std::wstring replaceText;          // -replace
    bool force = false;                // -force
    bool selectedOnly = false;         // extract only `selected`, not all files
};

// GetOpenFileNameW wrapper for zpaq / franzen archives.
bool BrowseForArchive(HWND owner, const std::wstring& initialDir, std::wstring& outPath);

// SHBrowseForFolderW wrapper (destination folder).
bool BrowseForFolder(HWND owner, const std::wstring& initialDir, std::wstring& outPath);

// Modal password prompt. `remember` is the state of the "Remember for this
// session" checkbox on return. Returns false when the user cancels.
bool PromptPassword(HWND owner, const wchar_t* title, const wchar_t* prompt,
                    std::wstring& password, bool& remember);

// Modal Extract dialog. `selected` may be empty (then "all files" is forced).
// `untilVersion` pre-fills -until (0 = latest).
bool PromptExtract(HWND owner, const std::wstring& archivePath,
                   const std::vector<std::wstring>& selected, int untilVersion,
                   ExtractOptions& out);

void ShowAbout(HWND owner);
void ShowError(HWND owner, const std::wstring& text);

} // namespace catpaq
