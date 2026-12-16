#include "core/backend_exe.h"

#include <algorithm>
#include <cstdio>

#include "core/archive_utils.h"
#include "core/json_line.h"
#include "core/process_io.h"

namespace catpaq {

namespace {

template <typename Fn>
void ReadPipeLines(HANDLE h, Fn&& onLine) {
    if (!h) return;
    char buf[8192];
    std::string pending;
    for (;;) {
        DWORD got = 0;
        const BOOL ok = ReadFile(h, buf, sizeof(buf), &got, nullptr);
        if (!ok || got == 0) break;
        pending.append(buf, got);
        size_t start = 0;
        for (;;) {
            const size_t nl = pending.find('\n', start);
            if (nl == std::string::npos) break;
            size_t end = nl;
            if (end > start && pending[end - 1] == '\r') --end;
            if (end > start) onLine(pending.substr(start, end - start));
            start = nl + 1;
        }
        if (start > 0) pending.erase(0, start);
        if (pending.size() > 16u * 1024u * 1024u) pending.clear(); // sanity cap
    }
    if (!pending.empty()) {
        while (!pending.empty() && (pending.back() == '\r' || pending.back() == '\n')) pending.pop_back();
        if (!pending.empty()) onLine(pending);
    }
}

std::wstring TrimW(std::wstring s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}

int64_t NumOf(const JsonValue& v, int64_t def = 0) {
    if (v.type != JsonValue::Type::Number) return def;
    if (v.isInteger) return v.integer;
    return (int64_t)v.number;
}

int ClampPct(int64_t v) {
    if (v < 0) return 0;
    if (v > 100) return 100;
    return (int)v;
}

// Base file name for an archive entry. Handles both slash styles, trailing
// separators, and Windows drive prefixes (including drive-relative forms such
// as "B:file.txt", which FileNameOf alone would leave prefixed with "B:").
std::wstring EntryBaseName(const std::wstring& entry) {
    std::wstring trimmed = entry;
    while (!trimmed.empty() && (trimmed.back() == L'\\' || trimmed.back() == L'/')) {
        trimmed.pop_back();
    }
    std::wstring name = FileNameOf(trimmed);
    if (name.size() >= 2 && name[1] == L':') {
        name.erase(0, 2);
        const size_t sep = name.find_last_of(L"\\/");
        if (sep != std::wstring::npos) name.erase(0, sep + 1);
    }
    return name;
}

} // namespace

BackendExe::BackendExe() = default;

BackendExe::~BackendExe() {
    SetNotify(nullptr, 0);
    Cancel();
    if (worker_.joinable()) worker_.join();
}

bool BackendExe::Locate() {
    if (!exePath_.empty() && FileExistsW(exePath_)) return true;
    const std::wstring candidate = JoinPath(GetExeDirectory(), L"zpaqfranz.exe");
    if (FileExistsW(candidate)) {
        exePath_ = candidate;
        return true;
    }
    exePath_.clear();
    return false;
}

void BackendExe::SetExecutablePath(const std::wstring& path) {
    exePath_ = path;
}

std::wstring BackendExe::ExecutablePath() const {
    return exePath_;
}

void BackendExe::SetNotify(HWND hwnd, UINT msg) {
    std::lock_guard<std::mutex> lock(notifyMu_);
    notifyHwnd_ = hwnd;
    notifyMsg_ = msg;
}

void BackendExe::Post(BackendEvent* ev) const {
    if (!ev) return;
    std::lock_guard<std::mutex> lock(notifyMu_);
    if (notifyHwnd_ && PostMessageW(notifyHwnd_, notifyMsg_, 0, (LPARAM)ev)) return;
    // No window (detached/closing) or PostMessage failed: the worker owns and
    // frees the event so nothing is leaked when the UI is gone.
    delete ev;
}

std::wstring BackendExe::BuildCommandLine(const OpRequest& req, bool redactPasswords) const {
    const std::wstring exe = exePath_.empty() ? L"zpaqfranz.exe" : exePath_;
    std::wstring cmd = QuoteArg(exe);
    switch (req.kind) {
        case OpKind::List:
            // No -out: with -json the complete listing (start, count, ver, f,
            // prog, msg, end) is then emitted on stdout as one JSON object per
            // line. (-out would divert count/ver/f to the file while leaving
            // start/msg/prog/end on stdout.)
            cmd += L" pakka " + QuoteArg(req.archivePath);
            cmd += L" -all -json -catpaqmode";
            break;
        case OpKind::Extract:
            cmd += L" x " + QuoteArg(req.archivePath);
            for (const auto& f : req.files) cmd += L" " + QuoteArg(f);
            if (!req.destPath.empty()) {
                if (req.files.empty()) {
                    // Extract all: -to is the destination folder.
                    cmd += L" -to " + QuoteArg(req.destPath);
                } else {
                    // Explicit selected files: zpaqfranz pairs every -to token
                    // 1-to-1 with the matching file argument and treats it as
                    // the exact output file path, not as a parent folder.
                    // Emit destDir\<basename> for each selected archive entry
                    // (EntryBaseName handles entries with drive prefixes,
                    // e.g. "B:/folder/file.txt" -> "file.txt").
                    for (const auto& f : req.files) {
                        const std::wstring name = EntryBaseName(f);
                        const std::wstring target = JoinPath(req.destPath, name.empty() ? f : name);
                        cmd += L" -to " + QuoteArg(target);
                    }
                }
            }
            if (req.untilVersion > 0) cmd += L" -until " + std::to_wstring(req.untilVersion);
            if (!req.findText.empty()) cmd += L" -find " + QuoteArg(req.findText);
            if (!req.replaceText.empty()) cmd += L" -replace " + QuoteArg(req.replaceText);
            if (req.flags & kOpForce) cmd += L" -force";
            if (req.allVersions) cmd += L" -all";
            cmd += L" -catpaqmode -json";
            break;
        case OpKind::Test:
            cmd += L" t " + QuoteArg(req.archivePath);
            for (const auto& f : req.files) cmd += L" " + QuoteArg(f);
            if (!req.findText.empty()) cmd += L" -find " + QuoteArg(req.findText);
            if (!req.replaceText.empty()) cmd += L" -replace " + QuoteArg(req.replaceText);
            if (req.allVersions) cmd += L" -all";
            cmd += L" -catpaqmode -json";
            break;
        case OpKind::Add: {
            cmd += L" a " + QuoteArg(req.archivePath);
            for (const auto& f : req.files) cmd += L" " + QuoteArg(f);
            int level = req.compressionLevel;
            if (level < 0) level = 0;
            if (level > 5) level = 5;
            cmd += L" -m" + std::to_wstring(level);
            if (req.threads > 0) cmd += L" -threads " + std::to_wstring(req.threads);
            if (req.flags & kOpForce) cmd += L" -force";
            if (req.flags & kOpLongPath) cmd += L" -longpath";
            if (req.flags & kOpVerbose) cmd += L" -verbose";
            if (!req.destPath.empty()) cmd += L" -to " + QuoteArg(req.destPath);
            if (!req.findText.empty()) cmd += L" -find " + QuoteArg(req.findText);
            if (!req.replaceText.empty()) cmd += L" -replace " + QuoteArg(req.replaceText);
            if (!req.comment.empty()) cmd += L" -comment " + QuoteArg(req.comment);
            cmd += L" -catpaqmode -json";
            break;
        }
        case OpKind::Hash:
            cmd += L" hash";
            for (const auto& f : req.files) cmd += L" " + QuoteArg(f);
            cmd += L" -catpaqmode -terse sha256";
            break;
    }
    if (!req.passwordAes.empty()) {
        cmd += L" -key " + QuoteArg(redactPasswords ? L"***" : req.passwordAes);
    }
    if (!req.passwordFranzen.empty()) {
        cmd += L" -franzen " + QuoteArg(redactPasswords ? L"***" : req.passwordFranzen);
    }
    return cmd;
}

bool BackendExe::Start(const OpRequest& req) {
    if (req.kind == OpKind::Hash) {
        auto* ev = new BackendEvent();
        ev->kind = BackendEventKind::Log;
        ev->op = req.kind;
        ev->severity = kSevWarn;
        ev->text = std::wstring(L"Operation '") + OpKindName(req.kind) +
                   L"' is not implemented yet (deferred to the static backend).";
        Post(ev);
        return false;
    }

    bool expected = false;
    if (!busy_.compare_exchange_strong(expected, true)) return false;
    if (worker_.joinable()) worker_.join();
    cancel_.store(false);
    worker_ = std::thread(&BackendExe::Worker, this, req);
    return true;
}

void BackendExe::Cancel() {
    cancel_.store(true);
    std::lock_guard<std::mutex> lock(procMu_);
    if (proc_) proc_->Terminate();
}

void BackendExe::HandleStdoutLine(const std::wstring& rawLine, const OpRequest& req, ArchiveData& data,
                                  bool& hasEndRc, int& endRc) const {
    const std::wstring line = TrimW(rawLine);
    if (line.empty()) return;

    auto log = [&](const std::wstring& text, int sev) {
        auto* ev = new BackendEvent();
        ev->kind = BackendEventKind::Log;
        ev->op = req.kind;
        ev->severity = sev;
        ev->text = text;
        Post(ev);
    };

    JsonValue v;
    if (!ParseJsonLine(line, v) || v.type != JsonValue::Type::Object) {
        // Not JSON (old zpaqfranz without -json, or stray output): show as-is.
        log(line, kSevInfo);
        return;
    }

    auto parseF = [&](const JsonValue& obj) {
        const JsonValue* fj = obj.Find(L"f");
        const JsonValue* vj = obj.Find(L"v");
        if (!fj || fj->type != JsonValue::Type::String) return;
        if (!vj || vj->type != JsonValue::Type::Array) return;
        ArchiveEntry entry;
        entry.path = fj->str;
        const auto& arr = vj->arr;
        // Flat triples: [version, date, size, version, date, size, ...]
        for (size_t i = 0; i + 2 < arr.size(); i += 3) {
            const int ver = (int)NumOf(arr[i]);
            const int64_t date = NumOf(arr[i + 1]);
            const int64_t size = NumOf(arr[i + 2]);
            if (ver < 1) continue;
            FileVersion fv;
            fv.version = ver;
            fv.date = (date > 0) ? date : 0;
            fv.deleted = (date <= 0);
            fv.size = fv.deleted ? 0 : (uint64_t)std::max<int64_t>(0, size);
            entry.versions.push_back(fv);
        }
        if (entry.versions.empty()) return;
        data.entries.push_back(std::move(entry));
    };

    // The per-file line has no "ev" member: {"f":"path","v":[...]}
    if (!v.Has(L"ev")) {
        if (v.Has(L"f")) parseF(v);
        return;
    }

    const std::wstring ev = v.GetString(L"ev");
    if (ev == L"count") {
        data.countFiles = v.GetInt(L"files", 0);
        data.countVersions = v.GetInt(L"vers", 0);
        data.countRecs = v.GetInt(L"recs", 0);
        if (data.countFiles > 0) {
            const int64_t cap = std::min<int64_t>(data.countFiles, 4000000);
            data.entries.reserve((size_t)cap);
        }
    } else if (ev == L"ver") {
        GlobalVersion g;
        g.n = (int)v.GetInt(L"n", 0);
        g.date = v.GetInt(L"date", 0);
        g.add = v.GetInt(L"add", 0);
        g.del = v.GetInt(L"del", 0);
        g.bytes = v.GetInt(L"bytes", 0);
        data.versions.push_back(g);
    } else if (ev == L"f") {
        parseF(v);
    } else if (ev == L"prog") {
        ProgressInfo p;
        p.op = req.kind;
        p.phase = v.GetString(L"ph");
        p.percent = ClampPct(v.GetInt(L"pct", 0));
        p.done = v.GetInt(L"done", 0);
        p.total = v.GetInt(L"tot", 0);
        p.etaSec = (int)v.GetInt(L"eta", -1);
        p.filePercent = v.Has(L"pf") ? ClampPct(v.GetInt(L"pf", 0)) : -1;
        auto* e = new BackendEvent();
        e->kind = BackendEventKind::Progress;
        e->op = req.kind;
        e->progress = p;
        Post(e);
    } else if (ev == L"msg") {
        int sev = kSevInfo;
        const std::wstring s = v.GetString(L"sev");
        if (s == L"E") sev = kSevError;
        else if (s == L"W") sev = kSevWarn;
        std::wstring text = v.GetString(L"text");
        if (text.empty()) text = L"(empty message)";
        log(text, sev);
    } else if (ev == L"text") {
        const std::wstring text = v.GetString(L"text");
        if (!text.empty()) log(text, kSevInfo);
    } else if (ev == L"start") {
        const std::wstring ver = v.GetString(L"ver");
        log(L"zpaqfranz " + ver + L" started (" + v.GetString(L"cmd") + L")", kSevInfo);
    } else if (ev == L"end") {
        // rc may be null when zpaqfranz exited through a path that does not
        // know the code; the real process exit code is used then.
        if (!v.IsNull(L"rc")) {
            hasEndRc = true;
            endRc = (int)v.GetInt(L"rc", 0);
        }
    }
    // Unknown events are ignored for forward compatibility.
}

void BackendExe::Worker(OpRequest req) {
    auto makeLog = [&](const std::wstring& text, int sev) {
        auto* ev = new BackendEvent();
        ev->kind = BackendEventKind::Log;
        ev->op = req.kind;
        ev->severity = sev;
        ev->text = text;
        Post(ev);
    };

    const std::wstring shownCmd = BuildCommandLine(req, true);
    makeLog(L"> " + shownCmd, kSevInfo);

    PipeProcess proc;
    {
        std::lock_guard<std::mutex> lock(procMu_);
        proc_ = &proc;
    }

    std::wstring startError;
    if (!proc.Start(BuildCommandLine(req, false), startError)) {
        {
            std::lock_guard<std::mutex> lock(procMu_);
            proc_ = nullptr;
        }
        busy_.store(false);
        auto* ev = new BackendEvent();
        ev->kind = BackendEventKind::Failed;
        ev->op = req.kind;
        ev->text = L"Cannot start zpaqfranz: " + startError;
        Post(ev);
        return;
    }

    ArchiveData data;
    data.archivePath = req.archivePath;
    bool hasEndRc = false;
    int endRc = 0;

    std::thread errThread([&]() {
        ReadPipeLines(proc.StdErrRead(), [&](const std::string& raw) {
            const std::wstring w = TrimW(Utf8ToWide(raw));
            if (!w.empty()) makeLog(L"zpaqfranz: " + w, kSevWarn);
        });
    });

    ReadPipeLines(proc.StdOutRead(), [&](const std::string& raw) {
        HandleStdoutLine(Utf8ToWide(raw), req, data, hasEndRc, endRc);
    });
    errThread.join();

    const DWORD rawExit = proc.WaitAndGetExitCode();
    {
        std::lock_guard<std::mutex> lock(procMu_);
        proc_ = nullptr;
    }
    proc.Close();

    const int exitCode = hasEndRc ? endRc : (int)rawExit;
    const bool wasCancelled = cancel_.load() && exitCode != 0;
    busy_.store(false);

    if (exitCode == 0 && !wasCancelled) {
        if (req.kind == OpKind::List) {
            auto ready = std::make_shared<ArchiveData>(std::move(data));
            auto* ev = new BackendEvent();
            ev->kind = BackendEventKind::DataReady;
            ev->op = req.kind;
            ev->data = ready;
            Post(ev);
        } else {
            // Extract / Add / Test: the listing model is untouched; report
            // success (per-file messages were already forwarded as Log events).
            makeLog(std::wstring(OpKindName(req.kind)) + L" finished successfully.", kSevInfo);
        }
    } else if (!wasCancelled) {
        makeLog(std::wstring(L"zpaqfranz ") + OpKindName(req.kind) + L" failed (exit code " +
                    std::to_wstring(exitCode) + L")",
                kSevError);
        if (req.kind == OpKind::List && !data.entries.empty()) {
            makeLog(L"Partial listing discarded (" + std::to_wstring(data.entries.size()) + L" entries read).",
                    kSevWarn);
        }
    }

    auto* done = new BackendEvent();
    done->kind = BackendEventKind::Completed;
    done->op = req.kind;
    done->exitCode = exitCode;
    done->cancelled = wasCancelled;
    Post(done);
}

std::unique_ptr<IArchiveBackend> CreateExeBackend() {
    return std::unique_ptr<IArchiveBackend>(new BackendExe());
}

} // namespace catpaq
