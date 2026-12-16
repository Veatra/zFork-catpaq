// Thin ITaskbarList3 wrapper for taskbar progress (Windows 7+).
#pragma once

#include <windows.h>
#include <shobjidl.h>

namespace catpaq {

class TaskbarProgress {
public:
    TaskbarProgress() = default;
    ~TaskbarProgress() { Release(); }
    TaskbarProgress(const TaskbarProgress&) = delete;
    TaskbarProgress& operator=(const TaskbarProgress&) = delete;

    // Call once on the UI (STA) thread after CoInitializeEx.
    void Init();
    void Release();

    void SetState(HWND hwnd, TBPFLAG state);
    void SetValue(HWND hwnd, ULONGLONG completed, ULONGLONG total);
    void SetProgress(HWND hwnd, int percent); // 0..100 -> TBPF_NORMAL + value
    void Clear(HWND hwnd);                    // TBPF_NOPROGRESS + value 0/0

private:
    ITaskbarList3* taskbar_ = nullptr;
    bool ready_ = false;
};

} // namespace catpaq
