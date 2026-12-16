# Catpaq Win32 (Phase 1 skeleton)

A lean, native **Win32 C++17** reimplementation of Catpaq's shell for Windows 8.1+:
one statically linked executable, no runtime DLLs, pure Win32 API, ComCtl32 v6,
UTF-16 W-APIs and Per-Monitor DPI.

This is the **Phase 1 skeleton**. It proves the UI shell and the backend seam end
to end with a *thin live list*: opening an archive spawns the sibling
`zpaqfranz.exe` with `pakka -all -json` and renders the JSONL listing in a
virtual ListView. Extract / Add / Test / Hash report "not implemented" on the
Log tab for now.

## Build

```sh
make            # -> build/catpaq.exe  (MinGW-w64 cross build on Linux)
make clean
```

Toolchain: `x86_64-w64-mingw32-g++` / `x86_64-w64-mingw32-windres` (GCC 13,
`-std=c++17 -D_WIN32_WINNT=0x0603 -DUNICODE -D_UNICODE -static -mwindows`).

Run `catpaq.exe` next to `zpaqfranz.exe`. If `zpaqfranz.exe` is missing,
filesystem browsing still works; archive operations are disabled and the
status bar shows a warning.

## Layout

```
catpaq-win32/
├── Makefile
├── README.md
├── res/
│   ├── app.rc            icon, menu, accelerators, version info, manifest 24/1
│   ├── app.manifest      ComCtl32 6.0, PerMonitor DPI, supportedOS 7/8/8.1/10
│   ├── resource.h        resource + command + control IDs
│   └── catpaq.ico
└── src/
    ├── main.cpp          WinMain, COM, InitCommonControlsEx, argv[1] -> open archive
    ├── app.h             AppState: settings, backend, archive model, UI hooks
    ├── core/
    │   ├── archive_types.h     FileVersion / ArchiveEntry / GlobalVersion / ArchiveData
    │   ├── archive_backend.h   IArchiveBackend, OpRequest, BackendEvent, WM_APP_BACKEND_EVENT
    │   ├── archive_utils.h/.cpp paths, quoting, UTF-8, dates, sizes, magic detection
    │   ├── backend_exe.h/.cpp  zpaqfranz.exe subprocess + JSONL parser (Phase 1)
    │   ├── backend_static.cpp  Phase 2 factory stub (same interface, no UI changes)
    │   ├── json_line.h/.cpp    tiny zero-dependency JSON reader
    │   ├── process_io.h/.cpp   CreateProcessW + pipes + Job Object kill
    │   ├── settings.h/.cpp     catpaq.ini persistence (window, fonts, zoom, columns)
    │   ├── taskbar.h/.cpp      ITaskbarList3 progress wrapper
    │   └── dpi.h/.cpp          shcore!GetDpiForMonitor (dynamic) + GetDeviceCaps fallback
    └── ui/
        ├── widgets.h/.cpp      virtual ListView creation, safe cell text, fonts
        ├── main_window.h/.cpp  menu, toolbar, tabs, status bar, backend events
        ├── browse_view.h/.cpp  filesystem browser + archive-browse mode
        ├── versions_view.h/.cpp time-machine ListView over std::vector<ArchiveEntry>
        ├── log_view.h/.cpp     progress bar + append-only log
        ├── settings_view.h/.cpp font, zoom, language, associations stub
        └── dialogs.h/.cpp      Open-archive dialog, About, error box
```

## UI (Phase 1)

- **Menu** File (Open Archive, Close Archive, Exit), Archive (Extract, Extract all,
  Test, Test all versions, Add to Archive, Abort), View (Browse, Versions, Log,
  Settings, Browse Archive Contents, Show ALL versions, Refresh), Help (About).
- **Toolbar** Open, Extract, Test, Add, Abort (text buttons, same command IDs).
- **Tabs** Browse / Versions / Log / Settings.
- **Browse**: drive combo, path edit + Go, `..`, Refresh, "Back to files" (archive
  mode), filter edit, info label and a 6-column virtual ListView
  (Name, Size, Modified, Created, Attributes, Ext). Enumeration uses
  `FindFirstFileExW(FindExInfoBasic, FIND_FIRST_EX_LARGE_FETCH)` with a
  `FindFirstFileW` fallback. Double-click a folder to enter it, or a
  `.zpaq`/`.franzen` file to open it. *View > Browse Archive Contents* switches
  the same list to archive entries.
- **Versions**: info label, filter (`=exact` or substring), `Show ALL versions`
  checkbox, 5-column virtual ListView (File Name, Version, Date, Time, Size) and
  a time-machine trackbar over the global versions. Deleted records are drawn in
  red when "Show ALL versions" is on. The ListView is `LVS_OWNERDATA` and all
  text comes from `LVN_GETDISPINFOW`; the model is `std::vector<ArchiveEntry>`.
- **Log**: global progress bar plus read-only multiline log of every command,
  msg/text event and status message.
- **Settings**: font picker (`ChooseFontW`), zoom trackbar (100–200 %), language
  combo (English; loader deferred), debug-log checkbox, file-association stub,
  "Save settings now". All values persist in `catpaq.ini` next to the exe
  (geometry, maximized, font, zoom, column widths as logical 96-DPI pixels, last
  directory, show-all flag).

## Backend contract

`IArchiveBackend` is the only backend surface the UI knows:

```cpp
enum class OpKind { List, Extract, Add, Test, Hash };
struct OpRequest { OpKind kind; std::wstring archivePath; std::vector<std::wstring> files;
                   std::wstring destPath, passwordAes, passwordFranzen;
                   int untilVersion; bool allVersions; std::wstring findText, replaceText;
                   uint32_t flags; };
class IArchiveBackend {
    bool Locate(); void SetExecutablePath(...); std::wstring ExecutablePath();
    void SetNotify(HWND hwnd, UINT msg); bool Start(const OpRequest&);
    void Cancel(); bool Busy(); std::wstring BuildCommandLine(const OpRequest&, bool redact);
};
```

`BackendExe` (Phase 1) and `CreateStaticBackend()` (Phase 2, currently returns
`nullptr`) are the two factories; `main.cpp` picks one.

### Worker / UI ownership rules

- `Start()` flips `busy_` atomically and spawns a `std::thread` worker.
- The worker allocates each `BackendEvent` on the heap and calls
  `PostMessage(hwnd, WM_APP_BACKEND_EVENT, 0, (LPARAM)event)`.
- If `PostMessage` fails, or no notify window is set, the worker deletes the
  event itself.
- The UI thread deletes every event it receives. On `WM_DESTROY` the window
  first calls `SetNotify(nullptr, 0)` (so no further event can be posted), then
  calls `Cancel()`, then drains any queued `WM_APP_BACKEND_EVENT` messages and
  deletes their payloads, then resets the backend (joining the worker) before
  saving settings. No pointer can leak when the window closes mid-operation.
- `Cancel()` sets `std::atomic` flags and calls `TerminateJobObject` on the
  process's Job Object (with `TerminateProcess` fallback), so a blocked pipe read
  unblocks immediately.

### zpaqfranz `-json` protocol as implemented

`BackendExe::BuildCommandLine(List)` produces:

```
"<exe>" pakka "<archive>" -all -json -catpaqmode [-key "<pw>"] [-franzen "<pw>"]
```

No `-out` is passed: with `-json` the whole listing goes to stdout as one JSON
object per line (`start`, `count`, `ver`, bare per-file `{"f":..,"v":[..]}`,
interspersed `prog`, `msg`/`text`, and `end`), whereas `-out file` would divert
only `count`/`ver`/`f` into the file and leave `start`/`msg`/`prog`/`end` on
stdout. `prog` is emitted with phase `dec` while reading the archive and `lst`
while writing the file list (`ph` is forwarded to the UI, `pf` is optional).
`end.rc` may be `null`, in which case the real process exit code is used. The
parser tolerates `{"ev":"f",...}` as well, logs non-JSON stdout lines verbatim,
and forwards stderr lines as warnings prefixed `zpaqfranz:`.

## Deferred to later phases

Extract/Add/Test dialogs and password prompts, the Hash submenu, hidden
paths/trees, language `.ini` loading, self-update and SHA-256 verification, file
association registration, `BackendStatic` (direct embedding of the zpaqfranz
engine behind `IArchiveBackend`).
