// Child process with captured stdout/stderr, no console window, and a Job
// Object so cancellation reliably kills the whole process tree.
#pragma once

#include <windows.h>

#include <string>

namespace catpaq {

class PipeProcess {
public:
    PipeProcess() = default;
    ~PipeProcess();
    PipeProcess(const PipeProcess&) = delete;
    PipeProcess& operator=(const PipeProcess&) = delete;

    // Starts cmdLine (UTF-16) with stdout/stderr pipes and stdin = NUL.
    // On success, read handles are available via StdOutRead()/StdErrRead() and
    // remain owned by this object (closed by Close()/destructor).
    bool Start(const std::wstring& cmdLine, std::wstring& error);

    HANDLE StdOutRead() const { return hStdOutRead_; }
    HANDLE StdErrRead() const { return hStdErrRead_; }

    // Waits for the process to exit and returns its exit code.
    DWORD WaitAndGetExitCode();

    // Thread-safe kill (Job Object terminate, process terminate fallback).
    void Terminate();

    // Closes every handle (safe to call more than once).
    void Close();

private:
    HANDLE hProcess_ = nullptr;
    HANDLE hJob_ = nullptr;
    HANDLE hStdOutRead_ = nullptr;
    HANDLE hStdErrRead_ = nullptr;
};

} // namespace catpaq
