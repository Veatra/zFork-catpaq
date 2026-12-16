// Operations the UI can request from a backend. BackendExe implements List,
// Extract, Add and Test through zpaqfranz.exe; Hash and the direct static
// embedding (BackendStatic) remain deferred.
#pragma once

#include <windows.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/archive_types.h"

namespace catpaq {

enum class OpKind { List, Extract, Add, Test, Hash };

inline const wchar_t* OpKindName(OpKind k) {
    switch (k) {
        case OpKind::List:    return L"List";
        case OpKind::Extract: return L"Extract";
        case OpKind::Add:     return L"Add";
        case OpKind::Test:    return L"Test";
        case OpKind::Hash:    return L"Hash";
    }
    return L"?";
}

// Bit flags for OpRequest::flags (kept minimal; mirrors the switches
// catpaq's Add/Extract dialogs pass through to zpaqfranz).
enum OpFlag : uint32_t {
    kOpForce       = 1u << 0,
    kOpVerbose     = 1u << 1,
    kOpAllVersions = 1u << 2,
    kOpTestOnly    = 1u << 3,
    kOpLongPath    = 1u << 4,
};

struct OpRequest {
    OpKind kind = OpKind::List;
    std::wstring archivePath;
    std::vector<std::wstring> files;   // extract/add targets
    std::wstring destPath;             // -to
    std::wstring passwordAes;          // -key
    std::wstring passwordFranzen;      // -franzen
    int untilVersion = 0;              // -until (0 = none)
    bool allVersions = false;          // -all (list/extract/test)
    std::wstring findText;             // -find
    std::wstring replaceText;          // -replace
    std::wstring comment;              // -comment (Add)
    int compressionLevel = 1;          // -m0..-m5 (Add)
    int threads = 0;                   // -threads N (0 = auto, Add)
    uint32_t flags = 0;
};

struct ProgressInfo {
    OpKind op = OpKind::List;
    std::wstring phase;        // "dec" | "prg" | "ext" | "lst"
    int percent = 0;           // 0..100
    int filePercent = -1;      // "pf" when present, else -1
    int64_t done = 0;
    int64_t total = 0;
    int etaSec = 0;            // seconds remaining, -1 = unknown
};

enum class BackendEventKind {
    Log,        // free text for the Log tab (text, severity)
    Progress,   // progress update (progress)
    DataReady,  // archive listing complete (data)
    Completed,  // operation finished (exitCode, cancelled)
    Failed,     // operation could not be started (text)
};

// Severity values carried by BackendEvent::severity / AppState log sink.
enum : int { kSevInfo = 0, kSevWarn = 1, kSevError = 2 };

// Heap-allocated by the worker thread and delivered to the UI with
// PostMessage(hwnd, msg, 0, (LPARAM)event). The UI thread always takes
// ownership and deletes it (including when draining on WM_DESTROY, or the
// worker itself deletes it if PostMessage fails / no notify window is set).
struct BackendEvent {
    BackendEventKind kind = BackendEventKind::Log;
    OpKind op = OpKind::List;
    int exitCode = 0;
    bool cancelled = false;
    int severity = kSevInfo;
    ProgressInfo progress;
    std::wstring text;
    std::shared_ptr<const ArchiveData> data;
};

constexpr UINT WM_APP_BACKEND_EVENT = WM_APP + 0x51;

class IArchiveBackend {
public:
    virtual ~IArchiveBackend() = default;

    // Locate the backend executable/tool; returns false when unavailable.
    virtual bool Locate() = 0;
    virtual void SetExecutablePath(const std::wstring& path) = 0;
    virtual std::wstring ExecutablePath() const = 0;

    // Where to PostMessage backend events (message WM_APP_BACKEND_EVENT).
    // Passing nullptr detaches: events posted afterwards are freed by the worker.
    virtual void SetNotify(HWND hwnd, UINT msg) = 0;

    // Starts an operation on a worker thread. Returns false if the backend is
    // busy, unavailable, or the operation is not implemented by this backend.
    virtual bool Start(const OpRequest& req) = 0;

    // Requests cancellation (thread-safe, callable from the UI thread).
    virtual void Cancel() = 0;

    virtual bool Busy() const = 0;

    // Builds the zpaqfranz command line for an operation (for logging/tests).
    // redactPasswords replaces password values with "***".
    virtual std::wstring BuildCommandLine(const OpRequest& req, bool redactPasswords) const = 0;
};

// Factory for the external backend (zpaqfranz.exe, JSONL protocol).
std::unique_ptr<IArchiveBackend> CreateExeBackend();

// Factory for the Phase 2B backend (direct static embedding). Returns nullptr
// in Phase 2A; the UI never names a concrete backend class.
std::unique_ptr<IArchiveBackend> CreateStaticBackend();

} // namespace catpaq
