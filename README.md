# Catpaq Win32 (Phase 2A + Add)

A lean, native **Win32 C++17** reimplementation of Catpaq's shell for Windows 8.1+:
one statically linked executable, no runtime DLLs, pure Win32 API, ComCtl32 v6,
UTF-16 W-APIs and Per-Monitor DPI.

Phase 1 delivered the UI shell and the thin live list. **Phase 2A** adds the
first write operations on the same `IArchiveBackend` seam:

- **List** (`pakka -all -json -catpaqmode`) — virtual ListViews over
  `std::vector<ArchiveEntry>`, time-machine version trackbar.
- **Extract** (`x archive [files...] -to <dest> ...`) — for an explicit
  selection, zpaqfranz's `-to` is an exact output file path paired 1-to-1 with
  each file (the client emits `destDir\<basename>` for every selected entry);
  Extract all passes `-to <destination folder>` with no file list.
- **Add to Archive** (`a <archive> <files...> -m<N> ... -catpaqmode -json`) —
  target `.zpaq` archive path, source file/folder list (pre-filled from Browse
  filesystem mode when available), compression levels `-m0`..`-m5`, optional
  AES `-key` and Franzen `-franzen` passwords, threads (`-threads N`),
  `-force`, `-longpath`, `-verbose`, `-to`, `-find`, `-replace`, `-comment`.
- **Test** (`t archive [-all] ... -catpaqmode -json`)
- Encrypted archive detection from magic bytes and modal password prompts
  (`-key` AES, `-franzen`), remembered for the session only.
- Extract/Add options dialogs, context menus in Browse (archive and filesystem
  modes) and Versions (including extracting the historical version under the
  cursor via `-until`).
- Multi-selection in both virtual ListViews (Ctrl+Click, Shift+Click, Ctrl+A)
  feeding Extract, Test and Add with every selected row.
- Live progress (Log progress bar, status bar, `ITaskbarList3` taskbar
  progress) and Abort/Cancel (Job Object termination).

Hash and the direct static embedding of the engine behind the same interface
are still deferred.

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
    │   ├── backend_exe.h/.cpp  zpaqfranz.exe subprocess + JSONL parser (List/Extract/Add/Test)
    │   ├── backend_static.cpp  Phase 2B factory stub (same interface, no UI changes)
    │   ├── json_line.h/.cpp    tiny zero-dependency JSON reader
    │   ├── process_io.h/.cpp   CreateProcessW + pipes + Job Object kill
    │   ├── settings.h/.cpp     catpaq.ini persistence (window, fonts, zoom, columns)
    │   ├── taskbar.h/.cpp      ITaskbarList3 progress wrapper
    │   └── dpi.h/.cpp          shcore!GetDpiForMonitor (dynamic) + GetDeviceCaps fallback
    └── ui/
        ├── widgets.h/.cpp      virtual ListView creation, safe cell text, fonts, DeferMoveWindows
        ├── main_window.h/.cpp  menu, toolbar, tabs, status bar, backend events, extract/add/test flows
        ├── browse_view.h/.cpp  filesystem browser + archive-browse mode + context menu
        ├── versions_view.h/.cpp time-machine ListView + context menu
        ├── log_view.h/.cpp     progress bar + append-only log
        ├── settings_view.h/.cpp font, zoom, language, associations stub
        └── dialogs.h/.cpp      password / extract / Add dialogs, pickers, About, error box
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
  (Name, Size, Modified, Created, Attributes, Ext). Both virtual ListViews
  allow multi-selection (Ctrl+Click, Shift+Click, Ctrl+A via `LVN_KEYDOWN`);
  Extract and Add collect every `LVNI_SELECTED` row. Enumeration uses
  `FindFirstFileExW(FindExInfoBasic, FIND_FIRST_EX_LARGE_FETCH)` with a
  `FindFirstFileW` fallback. Double-click a folder to enter it, or a
  `.zpaq`/`.franzen` file to open it. Right-click in archive-browse mode for
  *Extract selected entry...* / *Test archive* / *Refresh*; in filesystem mode
  for *Open archive* / *Add selected to ZPAQ...* / *Refresh*. *View > Browse
  Archive Contents* switches the same list to archive entries.
- **Versions**: info label, filter (`=exact` or substring), `Show ALL versions`
  checkbox, 5-column virtual ListView (File Name, Version, Date, Time, Size) and
  a time-machine trackbar over the global versions. Deleted records are drawn in
  red when "Show ALL versions" is on. Right-click: *Extract this version...*
  (`-until <version>`), *Extract latest version...*, *Test archive*.
- **Status bar**: three parts with DPI-scaled widths — part 0 ~130 px (status
  message), part 2 ~210 px (`Backend: ...`), and all remaining width in the
  middle archive pane. `SBT_TOOLTIPS` (`SBARS_TOOLTIPS`) enables tooltips for
  truncated status panes.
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

When extracting selected files, the dialog's folder is only a base folder:
`BackendExe` builds one `-to "<destDir>/<basename>"` token per selected archive
entry, matching zpaqfranz's 1-to-1 exact-output-path contract. Entries with a
Windows drive prefix (such as `B:/folder/file.txt`) are reduced to their base
name (`file.txt`) before joining with the destination folder.

## Add to Archive dialog

`IDD_ADD` collects:

- **Archive file** (`.zpaq` target), with a `GetSaveFileNameW` "Browse..." button
- **Files and folders to add** list, pre-filled with the selected Browse rows and
  editable with *Add files...* (multi-select), *Add folder...* and *Remove*
- **Compression level** (`-m0` Store .. `-m5` Best)
- **Threads** (blank/0 = automatic, N > 0 passes `-threads N`)
- **AES password** (`-key`) and **Franzen password** (`-franzen`)
- **Force** (`-force`), **Long paths** (`-longpath`), **Verbose** (`-verbose`)
- **-to**, **-find**, **-replace**, **-comment**

The dialog is opened from the toolbar *Add*, *Archive > Add to Archive...*, or
*Add selected to ZPAQ...* in the Browse filesystem context menu. Add runs on the
same worker/JSONL path as List/Extract/Test, so live progress, Log tab output,
taskbar progress and Abort work unchanged.

## Backend contract

`IArchiveBackend` is the only backend surface the UI knows:

```cpp
enum class OpKind { List, Extract, Add, Test, Hash };
struct OpRequest { OpKind kind; std::wstring archivePath; std::vector<std::wstring> files;
                   std::wstring destPath, passwordAes, passwordFranzen;
                   int untilVersion; bool allVersions; std::wstring findText, replaceText;
                   std::wstring comment; int compressionLevel; int threads;
                   uint32_t flags; };
class IArchiveBackend {
    bool Locate(); void SetExecutablePath(...); std::wstring ExecutablePath();
    void SetNotify(HWND hwnd, UINT msg); bool Start(const OpRequest&);
    void Cancel(); bool Busy(); std::wstring BuildCommandLine(const OpRequest&, bool redact);
};
```

`BackendExe` (Phase 1/2A) and `CreateStaticBackend()` (Phase 2B, currently
returns `nullptr`) are the two factories; `main.cpp` picks one. `Start()`
accepts `List`, `Extract`, `Add` and `Test`; `Hash` still posts a warning to
the Log tab and returns `false`.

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
x     "<archive>" [files...] [-to "<destFolder>"] [-until N] [-all] [-find a -replace b] [-force] -catpaqmode -json ...
x     "<archive>" "<file1>" "<file2>" ... -to "<destDir>/<file1base>" -to "<destDir>/<file2base>" ... -catpaqmode -json ...
a     "<archive>" <files...> -m<N> [-threads N] [-force] [-longpath] [-verbose]
      [-to a] [-find a] [-replace b] [-comment "c"] [-key "<pw>"] [-franzen "<pw>"] -catpaqmode -json
t     "<archive>" [files...] [-find a -replace b] [-all] -catpaqmode -json ...
```

Note: zpaqfranz's switch is `-threads N` (short form `-tN`); `-th` is not a
recognized zpaqfranz option and is not emitted.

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

Hash dialog/action and its JSON flow, `BackendStatic` (direct embedding of the
zpaqfranz engine behind `IArchiveBackend`), language `.ini` loading,
self-update and SHA-256 verification, file association registration.
