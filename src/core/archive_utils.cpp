#include "core/archive_utils.h"

#include <algorithm>
#include <cstring>
#include <cwctype>
#include <vector>

namespace catpaq {

bool FileExistsW(const std::wstring& path) {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirectoryExistsW(const std::wstring& path) {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring GetExeDirectory() {
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        DWORD n = GetModuleFileNameW(nullptr, buf.data(), (DWORD)buf.size());
        if (n == 0) return L".";
        if (n < buf.size() - 1) break;
        buf.resize(buf.size() * 2);
    }
    std::wstring full(buf.data());
    return ParentPath(full);
}

static bool IsSep(wchar_t c) { return c == L'\\' || c == L'/'; }

std::wstring ParentPath(const std::wstring& path) {
    if (path.empty()) return path;
    std::wstring p = path;
    // Drop trailing separators unless the path is a drive root like "C:\".
    while (p.size() > 1 && IsSep(p.back())) {
        if (p.size() == 3 && p[1] == L':') break;
        p.pop_back();
    }
    size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return L"";
    if (pos == 2 && p[1] == L':') return p.substr(0, 3); // "C:\"
    if (pos == 0) return p.substr(0, 1);                 // "\"
    return p.substr(0, pos);
}

std::wstring FileNameOf(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return path;
    return path.substr(pos + 1);
}

std::wstring ExtensionOf(const std::wstring& name) {
    size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot + 1 >= name.size()) return L"";
    return ToLowerW(name.substr(dot + 1));
}

std::wstring JoinPath(const std::wstring& dir, const std::wstring& name) {
    if (dir.empty()) return name;
    if (!name.empty() && (name[0] == L'\\' || name[0] == L'/')) return name;
    if (IsSep(dir.back())) {
        // Avoid "C:\\file" but keep the root separator.
        if (dir.size() == 1 || (dir.size() == 3 && dir[1] == L':')) return dir + name;
        return dir.substr(0, dir.size() - 1) + L"\\" + name;
    }
    return dir + L"\\" + name;
}

std::wstring QuoteArg(const std::wstring& arg) {
    if (arg.empty()) return L"\"\"";
    if (arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) return arg;
    std::wstring out;
    out.push_back(L'"');
    size_t backslashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') {
            ++backslashes;
        } else if (c == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
            backslashes = 0;
        } else {
            if (backslashes) out.append(backslashes, L'\\');
            backslashes = 0;
            out.push_back(c);
        }
    }
    if (backslashes) out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) {
        // Invalid UTF-8: fall back to the ANSI code page so text is not lost.
        n = MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), nullptr, 0);
        if (n <= 0) return L"";
        std::wstring w((size_t)n, L'\0');
        MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), &w[0], n);
        return w;
    }
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring FormatSize(uint64_t bytes) {
    wchar_t buf[96];
    if (bytes < 1024) {
        swprintf(buf, 96, L"%llu B", (unsigned long long)bytes);
        return buf;
    }
    static const wchar_t* kUnits[] = {L"KB", L"MB", L"GB", L"TB", L"PB"};
    double v = (double)bytes / 1024.0;
    int u = 0;
    while (v >= 1024.0 && u < 4) {
        v /= 1024.0;
        ++u;
    }
    swprintf(buf, 96, L"%.2f %ls", v, kUnits[u]);
    return buf;
}

bool SplitDate14(int64_t date, std::wstring& datePart, std::wstring& timePart) {
    datePart.clear();
    timePart.clear();
    if (date < 10000101000000LL || date > 99991231235959LL) return false;
    wchar_t raw[32];
    swprintf(raw, 32, L"%014lld", (long long)date);
    int mon = (raw[4] - L'0') * 10 + (raw[5] - L'0');
    int day = (raw[6] - L'0') * 10 + (raw[7] - L'0');
    int hh = (raw[8] - L'0') * 10 + (raw[9] - L'0');
    int mm = (raw[10] - L'0') * 10 + (raw[11] - L'0');
    int ss = (raw[12] - L'0') * 10 + (raw[13] - L'0');
    if (mon < 1 || mon > 12 || day < 1 || day > 31 || hh > 23 || mm > 59 || ss > 59) return false;
    datePart.assign(raw, 4);
    datePart.push_back(L'-');
    datePart.append(raw + 4, 2);
    datePart.push_back(L'-');
    datePart.append(raw + 6, 2);
    timePart.assign(raw + 8, 2);
    timePart.push_back(L':');
    timePart.append(raw + 10, 2);
    timePart.push_back(L':');
    timePart.append(raw + 12, 2);
    return true;
}

std::wstring FormatDate14(int64_t date) {
    std::wstring d, t;
    if (!SplitDate14(date, d, t)) return L"";
    return d + L" " + t;
}

std::wstring FormatFileTime(const FILETIME& ft) {
    if (ft.dwLowDateTime == 0 && ft.dwHighDateTime == 0) return L"";
    FILETIME local = {};
    if (!FileTimeToLocalFileTime(&ft, &local)) return L"";
    SYSTEMTIME st = {};
    if (!FileTimeToSystemTime(&local, &st)) return L"";
    wchar_t buf[32];
    swprintf(buf, 32, L"%04u-%02u-%02u %02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
    return buf;
}

std::wstring ToLowerW(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

bool ContainsNoCase(const std::wstring& haystack, const std::wstring& needle) {
    if (needle.empty()) return true;
    if (haystack.size() < needle.size()) return false;
    const std::wstring h = ToLowerW(haystack);
    const std::wstring n = ToLowerW(needle);
    return h.find(n) != std::wstring::npos;
}

bool EqualsNoCase(const std::wstring& a, const std::wstring& b) {
    if (a.size() != b.size()) return false;
    return CompareStringOrdinal(a.data(), (int)a.size(), b.data(), (int)b.size(), TRUE) == CSTR_EQUAL;
}

ArchiveType DetectArchiveType(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return ArchiveType::Unknown;
    unsigned char magic[8] = {};
    DWORD got = 0;
    BOOL ok = ReadFile(h, magic, 8, &got, nullptr);
    CloseHandle(h);
    if (!ok || got < 4) return ArchiveType::Unknown;
    if (magic[0] == 0x37 && magic[1] == 0x6B && magic[2] == 0x53 && magic[3] == 0x74) return ArchiveType::Zpaq;
    if (got == 8) {
        static const unsigned char kFranzenOld[8] = {0x46, 0x52, 0x41, 0x4E, 0x5A, 0x45, 0x4E, 0x1A};
        static const unsigned char kFranzenNew[8] = {0x46, 0x52, 0x45, 0x4E, 0x5A, 0x45, 0x4E, 0x1A};
        if (memcmp(magic, kFranzenOld, 8) == 0) return ArchiveType::FranzenOld;
        if (memcmp(magic, kFranzenNew, 8) == 0) return ArchiveType::FranzenNew;
    }
    // No known plain magic: zpaq assumes an AES salt.
    return ArchiveType::ZpaqAes;
}

const wchar_t* ArchiveTypeName(ArchiveType t) {
    switch (t) {
        case ArchiveType::Zpaq:       return L"ZPAQ";
        case ArchiveType::ZpaqAes:    return L"ZPAQ (AES-256)";
        case ArchiveType::FranzenOld: return L"ZPAQ (Franzen)";
        case ArchiveType::FranzenNew: return L"ZPAQ (AES + Franzen)";
        default:                      return L"Unknown";
    }
}

} // namespace catpaq
