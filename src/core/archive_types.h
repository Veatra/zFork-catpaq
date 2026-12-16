// Plain data model shared by every backend and UI view.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace catpaq {

// Archive container variants recognised by catpaq (see ucatpaqtypes.pas).
enum class ArchiveType {
    Unknown = 0,
    Zpaq,        // "7kSt" (zpaq / zpaqfranz)
    ZpaqAes,     // AES-wrapped archive (password prompt via -key)
    FranzenOld,  // "FRANZEN\x1a" legacy
    FranzenNew,  // "FRENZEN\x1a" current
};

// One recorded version of a file inside an archive.
struct FileVersion {
    int version = 0;          // zpaq version number (1..N)
    int64_t date = 0;         // YYYYMMDDHHMMSS, 0 == deleted
    uint64_t size = 0;        // uncompressed size in bytes
    bool deleted = false;     // date == 0
};

// One archive entry (a path plus all its recorded versions).
struct ArchiveEntry {
    std::wstring path;
    std::vector<FileVersion> versions;
};

// One global archive version (row of the "ver" JSON event).
struct GlobalVersion {
    int n = 0;
    int64_t date = 0;         // YYYYMMDDHHMMSS
    int64_t add = 0;          // added files
    int64_t del = 0;          // deleted files
    int64_t bytes = 0;        // bytes added
};

// Complete result of a "pakka -all -json" listing.
struct ArchiveData {
    std::wstring archivePath;
    int64_t countFiles = 0;    // "files" in the count event
    int64_t countVersions = 0; // "vers" in the count event
    int64_t countRecs = 0;     // "recs" in the count event
    std::vector<GlobalVersion> versions;
    std::vector<ArchiveEntry> entries;
};

} // namespace catpaq
