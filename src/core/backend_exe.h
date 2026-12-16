// Phase 1/2A backend: drives the external zpaqfranz.exe and reads its JSONL
// (-json) protocol from stdout. List, Extract, Add and Test are live; Hash
// reports "not implemented yet" on the Log tab (deferred to the static backend).
#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "core/archive_backend.h"

namespace catpaq {

class PipeProcess;

class BackendExe final : public IArchiveBackend {
public:
    BackendExe();
    ~BackendExe() override;

    bool Locate() override;
    void SetExecutablePath(const std::wstring& path) override;
    std::wstring ExecutablePath() const override;
    void SetNotify(HWND hwnd, UINT msg) override;
    bool Start(const OpRequest& req) override;
    void Cancel() override;
    bool Busy() const override { return busy_.load(); }
    std::wstring BuildCommandLine(const OpRequest& req, bool redactPasswords) const override;

private:
    void Worker(OpRequest req);
    void Post(BackendEvent* ev) const;
    void HandleStdoutLine(const std::wstring& line, const OpRequest& req, ArchiveData& data,
                          bool& hasEndRc, int& endRc) const;

    std::wstring exePath_; // UI thread only (Locate / SetExecutablePath / BuildCommandLine)

    mutable std::mutex notifyMu_;
    HWND notifyHwnd_ = nullptr;
    UINT notifyMsg_ = WM_APP_BACKEND_EVENT;

    std::thread worker_;
    std::atomic<bool> busy_{false};
    std::atomic<bool> cancel_{false};

    std::mutex procMu_;
    PipeProcess* proc_ = nullptr; // valid only while Worker runs
};

} // namespace catpaq
