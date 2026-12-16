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

// Options collected by the Add to Archive dialog.
struct AddOptions {
    std::wstring archivePath;                // target .zpaq archive
    std::vector<std::wstring> files;         // files/folders to add
    int compressionLevel = 1;                // -m0..-m5
    int threads = 0;                         // -threads N (0 = automatic)
    std::wstring passwordAes;                // -key
    std::wstring passwordFranzen;            // -franzen
    bool force = false;                      // -force
    bool longPath = false;                   // -longpath
    bool verbose = false;                    // -verbose
    std::wstring toText;                     // -to
    std::wstring findText;                   // -find
    std::wstring replaceText;                // -replace
    std::wstring comment;                    // -comment
};

// GetOpenFileNameW wrapper for zpaq / franzen archives.
bool BrowseForArchive(HWND owner, const std::wstring& initialDir, std::wstring& outPath);

// GetSaveFileNameW wrapper for the target .zpaq archive of Add to Archive.
bool BrowseForSaveArchive(HWND owner, const std::wstring& initialPath, std::wstring& outPath);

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

// Modal Add to Archive dialog. `initialFiles` pre-fills the source list (e.g.
// the selected rows of the Browse filesystem view); `initialDir` seeds the
// default archive path and file/folder pickers.
bool PromptAdd(HWND owner, const std::wstring& initialDir,
               const std::vector<std::wstring>& initialFiles, AddOptions& out);

void ShowAbout(HWND owner);
void ShowError(HWND owner, const std::wstring& text);

} // namespace catpaq
