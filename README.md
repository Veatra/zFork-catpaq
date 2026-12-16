# Catpaq Win32 (Phase 2A)

A lean, native **Win32 C++17** reimplementation of Catpaq's shell for Windows 8.1+:
one statically linked executable, no runtime DLLs, pure Win32 API, ComCtl32 v6,
UTF-16 W-APIs and Per-Monitor DPI.

Phase 1 delivered the UI shell and the thin live list. **Phase 2A** adds the
first write operations on the same `IArchiveBackend` seam:

- **List** (`pakka -all -json -catpaqmode`) — virtual ListViews over
  `std::vector<ArchiveEntry>`, time-machine version trackbar.
- **Extract** (`x archive [files...] -to <dest> [-until N] [-all] [-force]
  [-find a -replace b] -key ... -franzen ... -catpaqmode -json`)
- **Test** (`t archive [-all] ... -catpaqmode -json`)
- Encrypted archive detection from magic bytes and modal password prompts
  (`-key` AES, `-franzen`), remembered for the session only.
- Extract options dialog, context menus in Browse (archive mode) and Versions
  (including extracting the historical version under the cursor via `-until`).
- Live progress (Log progress bar, status bar, `ITaskbarList3` taskbar
  progress) and Abort/Cancel (Job Object termination).

Add to Archive and Hash (and the Phase 2B direct static embedding of the
engine behind the same interface) are still deferred.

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
│   ├── app.rc            icon, menu, accelerators, dialogs, version info, manifest 24/1
│   ├── app.manifest      ComCtl32 6.0, PerMonitor DPI, supportedOS 7/8/8.1/10
│   ├── resource.h        resource + command + control + dialog IDs
│   └── catpaq.ico
└── src/
    ├── main.cpp          WinMain, COM, InitCommonControlsEx, argv[1] -> open archive
    ├── app.h             AppState: settings, backend, archive model, session passwords, UI hooks
    ├── core/
    │   ├── archive_types.h     FileVersion / ArchiveEntry / GlobalVersion / ArchiveData
    │   ├── archive_backend.h   IArchiveBackend, OpRequest, BackendEvent, WM_APP_BACKEND_EVENT
    │   ├── archive_utils.h/.cpp paths, quoting, UTF-8, dates, sizes, magic detection
    │   ├── backend_exe.h/.cpp  zpaqfranz.exe subprocess + JSONL parser (List/Extract/Test)
    │   ├── backend_static.cpp  Phase 2B factory stub (same interface, no UI changes)
    │   ├── json_line.h/.cpp    tiny zero-dependency JSON reader
    │   ├── process_io.h/.cpp   CreateProcessW + pipes + Job Object kill
    │   ├── settings.h/.cpp     catpaq.ini persistence (window, fonts, zoom, columns)
    │   ├── taskbar.h/.cpp      ITaskbarList3 progress wrapper
    │   └── dpi.h/.cpp          shcore!GetDpiForMonitor (dynamic) + GetDeviceCaps fallback
    └── ui/
        ├── widgets.h/.cpp      virtual ListView creation, safe cell text, fonts, DeferMoveWindows
        ├── main_window.h/.cpp  menu, toolbar, tabs, status bar, backend events, extract/test flows
        ├── browse_view.h/.cpp  filesystem browser + archive-browse mode + context menu
        ├── versions_view.h/.cpp time-machine ListView + context menu
        ├── log_view.h/.cpp     progress bar + append-only log
        ├── settings_view.h/.cpp font, zoom, language, associations stub
        └── dialogs.h/.cpp      password / extract dialogs, folder picker, About, error box
```

## UI

- **Menu** File (Open Archive, Close Archive, Exit), Archive (Extract, Extract
  all, Test, Test all versions, Add to Archive, Abort), View (Browse, Versions,
  Log, Settings, Browse Archive Contents, Show ALL versions, Refresh), Help.
- **Toolbar** Open, Extract, Test, Add, Abort (text buttons, same command IDs).
  It is explicitly sized/positioned in `MainWindow::Layout` because a
  `CCS_NORESIZE` toolbar keeps its creation width (0) after `TB_AUTOSIZE`.
- **Tabs** Browse / Versions / Log / Settings. All layout passes move controls
  atomically (`BeginDeferWindowPos`/`DeferWindowPos`/`EndDeferWindowPos`, with a
  `MoveWindow` fallback) and then `RedrawWindow(... RDW_INVALIDATE | RDW_ERASE |
  RDW_ALLCHILDREN)`; parent windows are `WS_CLIPCHILDREN`. Buttons are placed
  right-to-left from the client edge so they never overlap and never leave
  stale "Ref esh" pixels behind.
- **Wide formatting**: every `swprintf` uses `%ls` for wide-string arguments.
  MinGW's strict-ANSI printf treats `%s` as `char*`, which truncated names at
  the first byte (`[2026-...]` became `[`).
- **Browse**: drive combo, path edit + Go, `..`, Refresh, "Back to files"
  (archive mode), filter edit, info label and a 6-column virtual ListView
  (Name, Size, Modified, Created, Attributes, Ext). Enumeration uses
  `FindFirstFileExW(FindExInfoBasic, FIND_FIRST_EX_LARGE_FETCH)` with a
  `FindFirstFileW` fallback. Double-click a folder to enter it, or a
  `.zpaq`/`.franzen` file to open it. In archive-browse mode double-click an
  entry to extract it; right-click for *Extract selected entry...* / *Test
  archive* / *Refresh*. *View > Browse Archive Contents* switches the same list
  to archive entries.
- **Versions**: info label, filter (`=exact` or substring), `Show ALL versions`
  checkbox, 5-column virtual ListView (File Name, Version, Date, Time, Size) and
  a time-machine trackbar over the global versions. Deleted records are drawn in
  red when "Show ALL versions" is on. Right-click: *Extract this version...*
  (`-until <version>`), *Extract latest version...*, *Test archive*.
- **Log**: global progress bar plus read-only multiline log of every command
  (password redacted as `***`), msg/text event and status message.
- **Settings**: font picker (`ChooseFontW`), zoom trackbar (100–200 %),
  language combo (English; loader deferred), debug-log checkbox, file
  association stub, "Save settings now". Values persist in `catpaq.ini` next to
  the exe (geometry, maximized, font, zoom, column widths as logical 96-DPI
  pixels, last directory, show-all flag). Passwords are never persisted.

## Passwords and encrypted archives

`DetectArchiveType` reads the first 8 bytes:

| Magic | Type | Prompt / flag |
|---|---|---|
| `7kSt` | ZPAQ plain | none |
| `FRANZEN\x1a` | Franzen obfuscation | Franzen password (`-franzen`) |
| `FRENZEN\x1a` | AES + Franzen | AES (`-key`) first, then Franzen (`-franzen`) |
| anything else | ZPAQ AES-256 | AES password (`-key`) |

The password dialog (`IDD_PASSWORD`) is modal, masks input, and has a
"Remember for this session" checkbox (default on). Passwords live in
`AppState::passwordAes` / `passwordFranzen` only; they are cleared when another
archive is opened, when the archive is closed, and after a failed listing
(typically a wrong password) so the next open prompts again. Extract and Test
reuse `EnsurePasswords()`, prompting again if nothing was remembered. On the
command line passwords are quoted and shown redacted in the Log tab.

## Extract dialog

`IDD_EXTRACT` collects:

- **Destination folder** (`-to`), with a `SHBrowseForFolderW` "Browse..." button
- **Extract up to version** (`-until N`, pre-filled when opened from Versions)
- **All versions** (`-all`)
- **Find text / Replace with** (`-find` / `-replace`)
- **Overwrite existing files** (`-force`)
- **Selected file(s) only** vs **All files in archive** (forced to "all" when
  there is no selection, e.g. from the menu on an empty list)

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

`BackendExe` (Phase 1/2A) and `CreateStaticBackend()` (Phase 2B, currently
returns `nullptr`) are the two factories; `main.cpp` picks one. `Start()`
accepts `List`, `Extract` and `Test`; `Add` and `Hash` still post a warning to
the Log tab and return `false`.

### Worker / UI ownership rules

- `Start()` flips `busy_` atomically and spawns a `std::thread` worker.
- The worker allocates each `BackendEvent` on the heap and calls
  `PostMessage(hwnd, WM_APP_BACKEND_EVENT, 0, (LPARAM)event)`.
- If `PostMessage` fails, or no notify window is set, the worker deletes the
  event itself.
- The UI thread deletes every event it receives. On `WM_DESTROY` the window
  first calls `SetNotify(nullptr, 0)` (so no further event can be posted), then
  `Cancel()`, then drains any queued `WM_APP_BACKEND_EVENT` messages and deletes
  their payloads, then resets the backend (joining the worker) before saving
  settings.
- `Cancel()` sets `std::atomic` flags and calls `TerminateJobObject` on the
  process's Job Object (with `TerminateProcess` fallback), so a blocked pipe
  read unblocks immediately.
- `DataReady` is posted only for `List`; `Extract`/`Test` finish with a summary
  Log event and the shared `Completed` event, so the loaded listing is untouched.

### zpaqfranz command lines and `-json` protocol

```
pakka "<archive>" -all -json -catpaqmode [-key "<pw>"] [-franzen "<pw>"]
x     "<archive>" [files...] -to "<dest>" [-until N] [-all] [-find a -replace b] [-force] -catpaqmode -json ...
t     "<archive>" [files...] [-find a -replace b] [-all] -catpaqmode -json ...
```

No `-out` is ever passed: with `-json` the whole stream goes to stdout as one
JSON object per line, whereas `-out file` would divert only `count`/`ver`/`f`
into the file and leave `start`/`msg`/`prog`/`end` on stdout. `-json` implies
catpaq mode in zpaqfranz 65.21b+.

Events handled: `start` (proto/ver/cmd), `count` (files/vers/recs), `ver`
(n/date/add/del/bytes), bare per-file `{"f":"path","v":[ver,date,size,...]}`
triples (`date == 0` = deleted), `prog` (ph `dec|lst|prg|ext`, pct/done/tot/eta
and optional `pf`), `msg` (code/sev E|W|I/text), `text`, `end` (rc may be null →
real process exit code; sec). For `x`/`t` the file-level progress arrives in
`prog` with `ph:"ext"` (plus `dec` while reading the archive and `prog.pf` for
each file); the Log progress bar, status bar text and taskbar progress all
follow those events. The parser also tolerates `{"ev":"f",...}`, logs
non-JSON stdout lines verbatim, and forwards stderr lines as warnings prefixed
`zpaqfranz:`.

## Deferred to later phases

Add and Hash dialogs/actions, the `Add` JSON flow, `BackendStatic` (direct
embedding of the zpaqfranz engine behind `IArchiveBackend`), language `.ini`
loading, self-update and SHA-256 verification, file association registration.
