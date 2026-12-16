// Small string/path/date helpers shared by backend and UI.
#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

#include "core/archive_types.h"

namespace catpaq {

bool FileExistsW(const std::wstring& path);
bool DirectoryExistsW(const std::wstring& path);

std::wstring GetExeDirectory();
std::wstring JoinPath(const std::wstring& dir, const std::wstring& name);
std::wstring ParentPath(const std::wstring& path);
std::wstring FileNameOf(const std::wstring& path);
std::wstring ExtensionOf(const std::wstring& name); // without the dot, lowercase

// Windows command-line quoting (CommandLineToArgvW rules).
std::wstring QuoteArg(const std::wstring& arg);

std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);

// "1.23 MB (1,234,567 bytes)" style formatting (never throws).
std::wstring FormatSize(uint64_t bytes);

// zpaqfranz dates are integers YYYYMMDDHHMMSS (0 = deleted/none).
// Returns false when date is 0 or not a valid 14-digit stamp.
bool SplitDate14(int64_t date, std::wstring& datePart, std::wstring& timePart);
std::wstring FormatDate14(int64_t date);

// FILETIME (UTC from FindFirstFileW) -> local "YYYY-MM-DD HH:MM".
std::wstring FormatFileTime(const FILETIME& ft);

std::wstring ToLowerW(std::wstring s);
bool ContainsNoCase(const std::wstring& haystack, const std::wstring& needle);
bool EqualsNoCase(const std::wstring& a, const std::wstring& b);

// Magic-byte detection mirroring catpaq's ucatpaqtypes.pas.
ArchiveType DetectArchiveType(const std::wstring& path);
const wchar_t* ArchiveTypeName(ArchiveType t);

} // namespace catpaq
