#include "core/taskbar.h"

namespace catpaq {

namespace {
// Local GUID definitions so we do not depend on INITGUID / libuuid symbols
// being pulled in for these two interfaces.
const GUID kCLSID_TaskbarList = {0x56fdf344, 0xfd6d, 0x11d0, {0x95, 0x8a, 0x00, 0x60, 0x97, 0xc9, 0xa0, 0x90}};
const GUID kIID_ITaskbarList3 = {0xea1afb91, 0x9e28, 0x4b86, {0x90, 0xe9, 0x9e, 0x9f, 0x8a, 0x5e, 0xef, 0xaf}};
} // namespace

void TaskbarProgress::Init() {
    if (taskbar_) return;
    void* p = nullptr;
    const HRESULT hr = CoCreateInstance(kCLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, kIID_ITaskbarList3, &p);
    if (FAILED(hr) || !p) return;
    taskbar_ = static_cast<ITaskbarList3*>(p);
    if (FAILED(taskbar_->HrInit())) {
        taskbar_->Release();
        taskbar_ = nullptr;
        return;
    }
    ready_ = true;
}

void TaskbarProgress::Release() {
    if (taskbar_) {
        taskbar_->Release();
        taskbar_ = nullptr;
    }
    ready_ = false;
}

void TaskbarProgress::SetState(HWND hwnd, TBPFLAG state) {
    if (!ready_ || !hwnd) return;
    taskbar_->SetProgressState(hwnd, state);
}

void TaskbarProgress::SetValue(HWND hwnd, ULONGLONG completed, ULONGLONG total) {
    if (!ready_ || !hwnd) return;
    taskbar_->SetProgressValue(hwnd, completed, total);
}

void TaskbarProgress::SetProgress(HWND hwnd, int percent) {
    if (!ready_ || !hwnd) return;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    taskbar_->SetProgressState(hwnd, TBPF_NORMAL);
    taskbar_->SetProgressValue(hwnd, (ULONGLONG)percent, 100);
}

void TaskbarProgress::Clear(HWND hwnd) {
    if (!ready_ || !hwnd) return;
    taskbar_->SetProgressState(hwnd, TBPF_NOPROGRESS);
    taskbar_->SetProgressValue(hwnd, 0, 0);
}

} // namespace catpaq
