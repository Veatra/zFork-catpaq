#include "core/process_io.h"

#include <vector>

namespace catpaq {

namespace {

std::wstring FormatLastError(DWORD code) {
    wchar_t* buf = nullptr;
    const DWORD n = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&buf, 0, nullptr);
    std::wstring msg;
    if (n && buf) {
        msg.assign(buf, n);
        while (!msg.empty() && (msg.back() == L'\r' || msg.back() == L'\n' || msg.back() == L' ')) msg.pop_back();
    }
    if (buf) LocalFree(buf);
    if (msg.empty()) {
        wchar_t num[32];
        swprintf(num, 32, L"error %lu", (unsigned long)code);
        msg = num;
    }
    return msg;
}

} // namespace

PipeProcess::~PipeProcess() {
    Close();
}

bool PipeProcess::Start(const std::wstring& cmdLine, std::wstring& error) {
    Close();
    error.clear();

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE outRead = nullptr, outWrite = nullptr;
    HANDLE errRead = nullptr, errWrite = nullptr;
    HANDLE nulIn = nullptr;

    auto cleanup = [&]() {
        if (outRead) CloseHandle(outRead);
        if (outWrite) CloseHandle(outWrite);
        if (errRead) CloseHandle(errRead);
        if (errWrite) CloseHandle(errWrite);
        if (nulIn) CloseHandle(nulIn);
        outRead = outWrite = errRead = errWrite = nulIn = nullptr;
    };

    if (!CreatePipe(&outRead, &outWrite, &sa, 0) || !CreatePipe(&errRead, &errWrite, &sa, 0)) {
        error = L"CreatePipe failed: " + FormatLastError(GetLastError());
        cleanup();
        return false;
    }
    // Only the child's write ends are inherited.
    SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(errRead, HANDLE_FLAG_INHERIT, 0);

    nulIn = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (nulIn == INVALID_HANDLE_VALUE) {
        nulIn = nullptr;
        error = L"Cannot open NUL for stdin: " + FormatLastError(GetLastError());
        cleanup();
        return false;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = nulIn;
    si.hStdOutput = outWrite;
    si.hStdError = errWrite;

    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> mutableCmd(cmdLine.begin(), cmdLine.end());
    mutableCmd.push_back(L'\0');

    const BOOL created = CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, TRUE,
                                        CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    const DWORD createErr = created ? 0 : GetLastError();

    // Parent no longer needs the child's ends of the pipes or the NUL handle.
    CloseHandle(outWrite);
    CloseHandle(errWrite);
    CloseHandle(nulIn);
    outWrite = errWrite = nulIn = nullptr;

    if (!created) {
        error = L"CreateProcessW failed: " + FormatLastError(createErr);
        cleanup();
        return false;
    }

    hProcess_ = pi.hProcess;
    hStdOutRead_ = outRead;
    hStdErrRead_ = errRead;

    // Job object: closing the last handle (or TerminateJobObject) kills the
    // child and any descendants. Failure to assign is non-fatal; we still have
    // TerminateProcess as a fallback.
    hJob_ = CreateJobObjectW(nullptr, nullptr);
    if (hJob_) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (SetInformationJobObject(hJob_, JobObjectExtendedLimitInformation, &li, sizeof(li))) {
            if (!AssignProcessToJobObject(hJob_, pi.hProcess)) {
                // e.g. already inside an incompatible job: keep going.
            }
        }
    }

    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    return true;
}

DWORD PipeProcess::WaitAndGetExitCode() {
    if (!hProcess_) return 1;
    WaitForSingleObject(hProcess_, INFINITE);
    DWORD code = 1;
    if (!GetExitCodeProcess(hProcess_, &code)) code = 1;
    return code;
}

void PipeProcess::Terminate() {
    if (hJob_) TerminateJobObject(hJob_, 1);
    if (hProcess_) TerminateProcess(hProcess_, 1);
}

void PipeProcess::Close() {
    if (hStdOutRead_) { CloseHandle(hStdOutRead_); hStdOutRead_ = nullptr; }
    if (hStdErrRead_) { CloseHandle(hStdErrRead_); hStdErrRead_ = nullptr; }
    if (hJob_) { CloseHandle(hJob_); hJob_ = nullptr; }
    if (hProcess_) { CloseHandle(hProcess_); hProcess_ = nullptr; }
}

} // namespace catpaq
