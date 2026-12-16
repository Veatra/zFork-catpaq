#include "ui/main_window.h"

#include <algorithm>
#include <vector>

#include "core/archive_utils.h"
#include "core/dpi.h"
#include "resource.h"
#include "ui/dialogs.h"
#include "ui/widgets.h"

namespace catpaq {

namespace {
constexpr const wchar_t* kMainClass = L"CatpaqMainWindow";
constexpr int kTabCount = 4;
} // namespace

MainWindow::MainWindow(AppState& app) : app_(app) {
    // Install hooks before the window exists: views may report during creation.
    app_.log = [this](const std::wstring& text, int sev) { LogLine(text, sev); };
    app_.status = [this](const std::wstring& text) { SetStatusText(text); };
    app_.commandsChanged = [this]() { UpdateCommandStates(); };
    app_.applyFontAndLayout = [this]() { ApplyFontAndLayout(); };
    app_.requestOpenArchive = [this](const std::wstring& path) { OpenArchivePath(path); };
    app_.requestExtract = [this](const std::vector<std::wstring>& files, int until) {
        OnExtractRequested(files, until);
    };
    app_.requestTest = [this](const std::vector<std::wstring>& files, bool allVersions) {
        OnTestRequested(files, allVersions);
    };
    app_.requestAdd = [this](const std::vector<std::wstring>& files) { OnAddRequested(files); };
}

MainWindow::~MainWindow() {
    if (app_.backend) app_.backend->SetNotify(nullptr, 0);
    app_.log = nullptr;
    app_.status = nullptr;
    app_.commandsChanged = nullptr;
    app_.applyFontAndLayout = nullptr;
    app_.requestOpenArchive = nullptr;
    app_.requestExtract = nullptr;
    app_.requestTest = nullptr;
    app_.requestAdd = nullptr;
    if (font_) {
        DeleteObject(font_);
        font_ = nullptr;
    }
    if (iconBig_) {
        DestroyIcon(iconBig_);
        iconBig_ = nullptr;
    }
    if (iconSmall_) {
        DestroyIcon(iconSmall_);
        iconSmall_ = nullptr;
    }
}

bool MainWindow::Create(int nCmdShow) {
    if (!EnsureWindowClass(kMainClass, WndProc, app_.hInstance)) return false;

    menu_ = LoadMenuW(app_.hInstance, MAKEINTRESOURCEW(IDR_MAINMENU));
    accel_ = LoadAcceleratorsW(app_.hInstance, MAKEINTRESOURCEW(IDR_ACCEL));

    const Settings& s = app_.settings;
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    int w = 1220, h = 800;
    if (s.winX != -32000 && s.winY != -32000) {
        x = s.winX;
        y = s.winY;
        w = s.winW;
        h = s.winH;
    }

    hwnd_ = CreateWindowExW(0, kMainClass, L"Catpaq - ZPAQ Archive Explorer",
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w, h, nullptr, menu_, app_.hInstance, this);
    if (!hwnd_) return false;

    // Title bar / taskbar icons (from the embedded RT_GROUP_ICON resource).
    iconBig_ = (HICON)LoadImageW(app_.hInstance, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                 GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    iconSmall_ = (HICON)LoadImageW(app_.hInstance, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    if (iconBig_) SendMessageW(hwnd_, WM_SETICON, ICON_BIG, (LPARAM)iconBig_);
    if (iconSmall_) SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, (LPARAM)iconSmall_);

    ShowWindow(hwnd_, s.maximized ? SW_SHOWMAXIMIZED : nCmdShow);
    UpdateWindow(hwnd_);
    return true;
}

void MainWindow::OpenArchivePath(const std::wstring& path) {
    OpenArchive(path);
}

int MainWindow::RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        // Tab navigation between controls of the active view.
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_TAB && !(GetKeyState(VK_CONTROL) & 0x8000)) {
            if (IsDialogMessageW(hwnd_, &msg)) continue;
        }
        if (accel_ && TranslateAcceleratorW(hwnd_, accel_, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}

bool MainWindow::OnCreate() {
    app_.dpi = DpiApi::Instance().GetDpiForHwnd(hwnd_);
    if (app_.backend) app_.backend->SetNotify(hwnd_, WM_APP_BACKEND_EVENT);
    taskbar_.Init();

    CreateToolbar();
    CreateStatusBar();
    CreateTabAndViews();

    RebuildFonts();
    activeTab_ = 0;
    SelectTab(0);

    statusPart0_.clear();
    LogLine(L"Catpaq Win32 0.2.0.0 (Phase 2A + Add) started.", kSevInfo);
    if (app_.backendAvailable && app_.backend) {
        LogLine(L"Backend: " + app_.backend->ExecutablePath(), kSevInfo);
        SetStatusText(L"Ready.");
    } else {
        LogLine(L"zpaqfranz.exe not found next to catpaq.exe: filesystem browsing works, archive operations are disabled.",
                kSevWarn);
        SetStatusText(L"zpaqfranz.exe not found - archive operations disabled; filesystem browsing still works.");
    }
    UpdateStatusParts();
    UpdateCommandStates();
    return true;
}

void MainWindow::CreateToolbar() {
    toolbar_ = CreateWindowExW(0, L"ToolbarWindow32", nullptr,
                               WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | TBSTYLE_LIST |
                                   CCS_NOPARENTALIGN | CCS_NODIVIDER | CCS_NORESIZE,
                               0, 0, 0, 0, hwnd_, (HMENU)(INT_PTR)IDC_TOOLBAR, app_.hInstance, nullptr);
    if (!toolbar_) return;
    SendMessageW(toolbar_, TB_BUTTONSTRUCTSIZE, (WPARAM)sizeof(TBBUTTON), 0);
    SendMessageW(toolbar_, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_MIXEDBUTTONS);

    static const wchar_t kStrings[] = L"Open\0Extract\0Test\0Add\0Abort\0";
    const int base = (int)SendMessageW(toolbar_, TB_ADDSTRINGW, 0, (LPARAM)kStrings);

    struct Def {
        int id;
        int str;
        bool sepAfter;
    };
    const Def defs[] = {
        {ID_FILE_OPEN, 0, true},
        {ID_ARCHIVE_EXTRACT, 1, false},
        {ID_ARCHIVE_TEST, 2, false},
        {ID_ARCHIVE_ADD, 3, true},
        {ID_ARCHIVE_ABORT, 4, false},
    };
    std::vector<TBBUTTON> btns;
    for (const auto& d : defs) {
        TBBUTTON tb{};
        tb.iBitmap = I_IMAGENONE;
        tb.idCommand = d.id;
        tb.fsState = TBSTATE_ENABLED;
        tb.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE | BTNS_SHOWTEXT;
        tb.iString = (INT_PTR)(base + d.str);
        btns.push_back(tb);
        if (d.sepAfter) {
            TBBUTTON sep{};
            sep.iBitmap = I_IMAGENONE;
            sep.fsState = TBSTATE_ENABLED;
            sep.fsStyle = BTNS_SEP;
            btns.push_back(sep);
        }
    }
    if (base >= 0) {
        SendMessageW(toolbar_, TB_ADDBUTTONSW, (WPARAM)btns.size(), (LPARAM)btns.data());
    }
    SendMessageW(toolbar_, TB_AUTOSIZE, 0, 0);
}

void MainWindow::CreateStatusBar() {
    status_ = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
                              WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP | SBT_TOOLTIPS, 0, 0, 0, 0, hwnd_,
                              (HMENU)(INT_PTR)IDC_STATUSBAR, app_.hInstance, nullptr);
    if (!status_) return;
    // Part 0: short status message (~130 px); part 1: wide archive pane
    // (all remaining width); part 2: backend status (~210 px from the right).
    const int part0 = app_.Scale(130);
    const int middle = std::max(part0 + app_.Scale(80), 620);
    const int parts[3] = {part0, middle, -1};
    SendMessageW(status_, SB_SETPARTS, 3, (LPARAM)parts);
}

void MainWindow::CreateTabAndViews() {
    tab_ = CreateWindowExW(0, L"SysTabControl32", L"", WS_CHILD | WS_VISIBLE | TCS_FOCUSNEVER | TCS_HOTTRACK, 0, 0, 0,
                           0, hwnd_, (HMENU)(INT_PTR)IDC_TAB, app_.hInstance, nullptr);
    static const wchar_t* kTabNames[kTabCount] = {L"Browse", L"Versions", L"Log", L"Settings"};
    if (tab_) {
        for (int i = 0; i < kTabCount; ++i) {
            TCITEMW ti{};
            ti.mask = TCIF_TEXT;
            ti.pszText = const_cast<LPWSTR>(kTabNames[i]);
            SendMessageW(tab_, TCM_INSERTITEMW, (WPARAM)i, (LPARAM)&ti);
        }
    }

    // Views are siblings of the tab control, created after it so they sit on
    // top, and are positioned inside the tab's display rectangle.
    browse_.reset(new BrowseView());
    browse_->Create(hwnd_, app_);
    versions_.reset(new VersionsView());
    versions_->Create(hwnd_, app_);
    log_.reset(new LogView());
    log_->Create(hwnd_, app_);
    settings_.reset(new SettingsView());
    settings_->Create(hwnd_, app_);
}

void MainWindow::Layout() {
    if (!hwnd_) return;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int cw = rc.right - rc.left;
    const int ch = rc.bottom - rc.top;

    // Toolbar: TB_AUTOSIZE computes the height, but a CCS_NORESIZE toolbar
    // keeps its creation width (0 here). Without the explicit MoveWindow it
    // stays a zero-width window, i.e. invisible above the tab control, and
    // the tab then starts at y=0.
    int top = 0;
    if (toolbar_) {
        SendMessageW(toolbar_, TB_AUTOSIZE, 0, 0);
        RECT tr{};
        GetWindowRect(toolbar_, &tr);
        int th = tr.bottom - tr.top;
        if (th < app_.Scale(18)) th = app_.Scale(30);
        MoveWindow(toolbar_, 0, 0, cw, th, TRUE);
        top = th;
    }

    int statusH = 0;
    if (status_) {
        SendMessageW(status_, WM_SIZE, 0, 0);
        RECT sr{};
        GetWindowRect(status_, &sr);
        statusH = sr.bottom - sr.top;
        const int part0 = app_.Scale(130);
        const int part2Width = app_.Scale(210);
        int middleRight = cw - part2Width;
        if (middleRight < part0) middleRight = part0;
        if (cw > 0 && middleRight > cw) middleRight = cw;
        const int parts[3] = {part0, middleRight, -1};
        SendMessageW(status_, SB_SETPARTS, 3, (LPARAM)parts);
    }

    const int tabW = cw > 0 ? cw : 0;
    const int tabH = ch - top - statusH > 0 ? ch - top - statusH : 0;

    RECT page{0, 0, tabW, tabH};
    if (tab_) {
        SendMessageW(tab_, TCM_ADJUSTRECT, FALSE, (LPARAM)&page);
        OffsetRect(&page, 0, top);
    }
    const int pw = page.right - page.left > 0 ? page.right - page.left : 0;
    const int ph = page.bottom - page.top > 0 ? page.bottom - page.top : 0;

    HWND views[kTabCount] = {
        browse_ ? browse_->Hwnd() : nullptr,
        versions_ ? versions_->Hwnd() : nullptr,
        log_ ? log_->Hwnd() : nullptr,
        settings_ ? settings_->Hwnd() : nullptr,
    };

    // One atomic pass: the tab and all four views are positioned together and
    // the uncovered area is erased, so resizing never leaves stale pixels.
    WindowMove moves[1 + kTabCount];
    int count = 0;
    if (tab_) moves[count++] = {tab_, 0, top, tabW, tabH};
    for (int i = 0; i < kTabCount; ++i) {
        if (!views[i]) continue;
        ShowWindow(views[i], i == activeTab_ ? SW_SHOW : SW_HIDE);
        moves[count++] = {views[i], page.left, page.top, pw, ph};
    }
    DeferMoveWindows(hwnd_, moves, count);

    if (activeTab_ >= 0 && activeTab_ < kTabCount && views[activeTab_]) {
        // Make sure the active view is above the tab control after resizes.
        SetWindowPos(views[activeTab_], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

void MainWindow::SelectTab(int index) {
    if (index < 0 || index >= kTabCount) index = 0;
    activeTab_ = index;
    if (tab_) SendMessageW(tab_, TCM_SETCURSEL, (WPARAM)index, 0);
    for (int i = 0; i < kTabCount; ++i) {
        HWND h = nullptr;
        switch (i) {
            case 0: h = browse_ ? browse_->Hwnd() : nullptr; break;
            case 1: h = versions_ ? versions_->Hwnd() : nullptr; break;
            case 2: h = log_ ? log_->Hwnd() : nullptr; break;
            case 3: h = settings_ ? settings_->Hwnd() : nullptr; break;
        }
        if (h) ShowWindow(h, i == index ? SW_SHOW : SW_HIDE);
    }
    Layout();
}

void MainWindow::RebuildFonts() {
    if (font_) {
        DeleteObject(font_);
        font_ = nullptr;
    }
    int pt = MulDiv(app_.settings.fontPt, app_.settings.zoom, 100);
    if (pt < 6) pt = 6;
    font_ = CreateAppFont(app_.settings.fontFace, pt, app_.dpi);
    if (font_ && hwnd_) {
        SendMessageW(hwnd_, WM_SETFONT, (WPARAM)font_, TRUE);
        SetFontToChildren(hwnd_, font_);
    }
}

void MainWindow::ApplyFontAndLayout() {
    RebuildFonts();
    Layout();
    if (browse_) browse_->ApplyDpi();
    if (versions_) versions_->ApplyDpi();
    if (log_) log_->Relayout();
    if (settings_) settings_->Relayout();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void MainWindow::UpdateCommandStates() {
    if (!hwnd_) return;
    const bool avail = app_.backendAvailable && app_.backend != nullptr;
    const bool busy = app_.busy;
    const bool haveArchive = app_.archive != nullptr;
    const bool canOpen = avail && !busy;
    const bool canUseArchive = avail && haveArchive && !busy;
    const bool canAdd = avail && !busy;
    const bool canClose = haveArchive || busy || !app_.archivePath.empty();

    struct State {
        int id;
        bool enable;
    };
    const State states[] = {
        {ID_FILE_OPEN, canOpen},
        {ID_FILE_CLOSE, canClose},
        {ID_FILE_EXIT, true},
        {ID_ARCHIVE_EXTRACT, canUseArchive},
        {ID_ARCHIVE_EXTRACT_ALL, canUseArchive},
        {ID_ARCHIVE_TEST, canUseArchive},
        {ID_ARCHIVE_TEST_ALL, canUseArchive},
        {ID_ARCHIVE_ADD, canAdd},
        {ID_ARCHIVE_ABORT, busy},
        {ID_VIEW_BROWSE, true},
        {ID_VIEW_VERSIONS, true},
        {ID_VIEW_LOG, true},
        {ID_VIEW_SETTINGS, true},
        {ID_VIEW_BROWSE_ARCHIVE, haveArchive},
        {ID_VIEW_SHOWALL, true},
        {ID_VIEW_REFRESH, true},
        {ID_HELP_ABOUT, true},
    };
    for (const auto& st : states) {
        if (menu_) EnableMenuItem(menu_, st.id, MF_BYCOMMAND | (st.enable ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)));
        if (toolbar_) SendMessageW(toolbar_, TB_ENABLEBUTTON, (WPARAM)st.id, MAKELPARAM(st.enable ? TRUE : FALSE, 0));
    }
}

void MainWindow::UpdateStatusParts() {
    if (!status_) return;
    SetStatusText(statusPart0_);

    std::wstring archivePart;
    if (app_.archive) {
        wchar_t buf[512];
        swprintf(buf, 512, L"%ls  -  %lld files, %lld versions",
                 FileNameOf(app_.archive->archivePath.empty() ? app_.archivePath : app_.archive->archivePath).c_str(),
                 (long long)app_.archive->countFiles, (long long)app_.archive->countVersions);
        archivePart = buf;
    } else if (app_.busy && !app_.archivePath.empty()) {
        archivePart = L"Loading " + FileNameOf(app_.archivePath) + L"...";
    } else {
        archivePart = L"No archive";
    }

    std::wstring backendPart;
    if (!app_.backend || !app_.backendAvailable) {
        backendPart = L"zpaqfranz.exe NOT FOUND - archive ops disabled";
    } else if (app_.busy) {
        backendPart = L"Backend: busy";
    } else {
        backendPart = L"Backend: zpaqfranz.exe OK";
    }
    SendMessageW(status_, SB_SETTEXTW, 1, (LPARAM)archivePart.c_str());
    SendMessageW(status_, SB_SETTEXTW, 2, (LPARAM)backendPart.c_str());
}

void MainWindow::SetStatusText(const std::wstring& text) {
    statusPart0_ = text;
    if (status_) SendMessageW(status_, SB_SETTEXTW, 0, (LPARAM)statusPart0_.c_str());
}

void MainWindow::LogLine(const std::wstring& text, int sev) {
    std::wstring line;
    if (sev == kSevError) line = L"ERROR: ";
    else if (sev == kSevWarn) line = L"WARN: ";
    line += text;
    if (log_) log_->Append(line);
    if (app_.settings.debugLog) {
        line += L"\n";
        OutputDebugStringW(line.c_str());
    }
}

void MainWindow::OnCommand(int id, int /*code*/) {
    switch (id) {
        case ID_FILE_OPEN: OnOpenArchive(); break;
        case ID_FILE_CLOSE: CloseArchive(); break;
        case ID_FILE_EXIT: PostMessageW(hwnd_, WM_CLOSE, 0, 0); break;
        case ID_ARCHIVE_EXTRACT: OnExtractRequested(CurrentSelection(), 0); break;
        case ID_ARCHIVE_EXTRACT_ALL: OnExtractRequested({}, 0); break;
        case ID_ARCHIVE_TEST: OnTestRequested({}, false); break;
        case ID_ARCHIVE_TEST_ALL: OnTestRequested({}, true); break;
        case ID_ARCHIVE_ADD: {
            std::vector<std::wstring> files;
            if (browse_ && browse_->CurrentMode() == BrowseView::Mode::Filesystem) {
                files = browse_->SelectedPaths();
            }
            OnAddRequested(files);
            break;
        }
        case ID_ARCHIVE_ABORT: DoAbort(); break;
        case ID_VIEW_BROWSE: SelectTab(0); break;
        case ID_VIEW_VERSIONS: SelectTab(1); break;
        case ID_VIEW_LOG: SelectTab(2); break;
        case ID_VIEW_SETTINGS: SelectTab(3); break;
        case ID_VIEW_BROWSE_ARCHIVE:
            if (!app_.archive) {
                SetStatusText(L"No archive loaded.");
                break;
            }
            if (browse_) browse_->ShowArchive(app_.archive);
            SelectTab(0);
            break;
        case ID_VIEW_SHOWALL:
            if (versions_) versions_->SetShowAll(!versions_->ShowAll());
            break;
        case ID_VIEW_REFRESH:
            if (activeTab_ == 0 && browse_) browse_->Refresh();
            else if (activeTab_ == 1 && versions_) versions_->Refresh();
            break;
        case ID_HELP_ABOUT: ShowAbout(hwnd_); break;
        default: break;
    }
}

void MainWindow::OnOpenArchive() {
    if (!app_.backendAvailable || !app_.backend) {
        SetStatusText(L"zpaqfranz.exe not found - archive operations are disabled.");
        return;
    }
    if (app_.busy) {
        SetStatusText(L"Another operation is still running.");
        return;
    }
    std::wstring dir = app_.settings.lastDir;
    if (dir.empty() || !DirectoryExistsW(dir)) dir = app_.currentDir;
    std::wstring path;
    if (!BrowseForArchive(hwnd_, dir, path)) return;
    OpenArchive(path);
}

void MainWindow::OpenArchive(const std::wstring& path) {
    if (!app_.backendAvailable || !app_.backend) {
        LogLine(L"zpaqfranz.exe not found - cannot open archive.", kSevWarn);
        SetStatusText(L"zpaqfranz.exe not found - archive operations are disabled.");
        return;
    }
    if (app_.busy) {
        SetStatusText(L"Another operation is still running.");
        return;
    }
    if (!FileExistsW(path)) {
        ShowError(hwnd_, L"Archive not found:\n" + path);
        return;
    }
    const std::wstring parent = ParentPath(path);
    if (!parent.empty()) app_.settings.lastDir = parent;

    const ArchiveType type = DetectArchiveType(path);
    if (type == ArchiveType::Unknown) {
        ShowError(hwnd_, L"Not a readable ZPAQ archive:\n" + path);
        SetStatusText(L"Not a readable archive.");
        return;
    }
    // A different archive invalidates passwords remembered for the old one.
    if (path != app_.archivePath || type != app_.archiveType) {
        app_.passwordAes.clear();
        app_.passwordFranzen.clear();
    }
    app_.archiveType = type;

    // Clear the previous archive while the new listing is being read.
    app_.archive.reset();
    app_.archivePath = path;
    if (versions_) versions_->SetArchive(nullptr);
    if (browse_ && browse_->CurrentMode() == BrowseView::Mode::Archive) browse_->LeaveArchiveMode();

    LogLine(L"Opening archive: " + path, kSevInfo);
    LogLine(std::wstring(L"Archive type: ") + ArchiveTypeName(type), kSevInfo);
    if (type == ArchiveType::ZpaqAes) {
        LogLine(L"Encrypted archive: an AES password (-key) is required.", kSevInfo);
    } else if (type == ArchiveType::FranzenOld) {
        LogLine(L"Obfuscated archive: a Franzen password (-franzen) is required.", kSevInfo);
    } else if (type == ArchiveType::FranzenNew) {
        LogLine(L"Encrypted + obfuscated archive: AES (-key) and Franzen (-franzen) passwords are required.", kSevInfo);
    }

    std::wstring aes, franzen;
    if (!EnsurePasswords(aes, franzen)) {
        app_.archivePath.clear();
        app_.archiveType = ArchiveType::Unknown;
        LogLine(L"Open cancelled: no password provided.", kSevWarn);
        SetStatusText(L"Open cancelled.");
        UpdateStatusParts();
        UpdateCommandStates();
        return;
    }

    OpRequest req;
    req.kind = OpKind::List;
    req.archivePath = path;
    req.allVersions = true;
    req.passwordAes = aes;
    req.passwordFranzen = franzen;

    // BackendExe::Start() spawns the worker thread. The worker posts all
    // events (Log/Progress/DataReady/Completed/Failed) to hwnd_.
    BeginOperation(req, L"Reading archive...");
}

void MainWindow::CloseArchive() {
    if (app_.backend && app_.busy) app_.backend->Cancel();
    app_.archive.reset();
    app_.archivePath.clear();
    app_.archiveType = ArchiveType::Unknown;
    app_.passwordAes.clear();
    app_.passwordFranzen.clear();
    if (versions_) versions_->SetArchive(nullptr);
    if (browse_ && browse_->CurrentMode() == BrowseView::Mode::Archive) browse_->LeaveArchiveMode();
    LogLine(L"Archive closed.", kSevInfo);
    SetStatusText(app_.busy ? L"Cancelling..." : L"Ready.");
    UpdateStatusParts();
    UpdateCommandStates();
}

std::vector<std::wstring> MainWindow::CurrentSelection() const {
    if (activeTab_ == 0 && browse_ && browse_->CurrentMode() == BrowseView::Mode::Archive) {
        return browse_->SelectedPaths();
    }
    if (activeTab_ == 1 && versions_) return versions_->SelectedPaths();
    return {};
}

bool MainWindow::EnsurePasswords(std::wstring& aes, std::wstring& franzen) {
    aes = app_.passwordAes;
    franzen = app_.passwordFranzen;
    const bool needAes = (app_.archiveType == ArchiveType::ZpaqAes ||
                          app_.archiveType == ArchiveType::FranzenNew);
    const bool needFranzen = (app_.archiveType == ArchiveType::FranzenOld ||
                              app_.archiveType == ArchiveType::FranzenNew);

    bool rememberAes = false;
    bool rememberFranzen = false;

    if (needAes && aes.empty()) {
        bool remember = true;
        if (!PromptPassword(hwnd_, L"AES Password Required", L"Enter AES password (-key):", aes, remember)) {
            return false;
        }
        rememberAes = remember;
    }
    if (needFranzen && franzen.empty()) {
        bool remember = true;
        if (!PromptPassword(hwnd_, L"Franzen Password Required", L"Enter Franzen password (-franzen):", franzen,
                            remember)) {
            return false;
        }
        rememberFranzen = remember;
    }
    // Only cache passwords once every required prompt succeeded, so cancelling
    // the second prompt of an AES+Franzen archive leaves no partial state.
    if (rememberAes) app_.passwordAes = aes;
    if (rememberFranzen) app_.passwordFranzen = franzen;
    return true;
}

bool MainWindow::BeginOperation(const OpRequest& req, const std::wstring& startStatus) {
    if (!app_.backend) return false;
    if (app_.busy) {
        SetStatusText(L"Another operation is still running.");
        return false;
    }
    if (log_) log_->SetProgress(0);
    taskbar_.SetProgress(hwnd_, 0);

    if (!app_.backend->Start(req)) {
        app_.busy = false;
        const std::wstring msg = std::wstring(L"Cannot start ") + OpKindName(req.kind) + L".";
        LogLine(msg, kSevError);
        SetStatusText(msg);
        UpdateStatusParts();
        UpdateCommandStates();
        return false;
    }
    app_.busy = true;
    SetStatusText(startStatus);
    UpdateStatusParts();
    UpdateCommandStates();
    return true;
}

void MainWindow::OnExtractRequested(const std::vector<std::wstring>& files, int untilVersion) {
    if (!app_.backend) return;
    if (!app_.archive || app_.archivePath.empty()) {
        SetStatusText(L"No archive loaded.");
        return;
    }
    if (app_.busy) {
        SetStatusText(L"Another operation is still running.");
        return;
    }

    ExtractOptions opt;
    if (!PromptExtract(hwnd_, app_.archivePath, files, untilVersion, opt)) return;

    std::wstring aes, franzen;
    if (!EnsurePasswords(aes, franzen)) {
        SetStatusText(L"Extract cancelled: no password provided.");
        return;
    }

    OpRequest req;
    req.kind = OpKind::Extract;
    req.archivePath = app_.archivePath;
    req.destPath = opt.destPath;
    req.untilVersion = opt.untilVersion;
    req.allVersions = opt.allVersions;
    req.findText = opt.findText;
    req.replaceText = opt.replaceText;
    if (opt.force) req.flags |= kOpForce;
    if (opt.selectedOnly) req.files = files;
    req.passwordAes = aes;
    req.passwordFranzen = franzen;

    LogLine(L"Extract to: " + opt.destPath +
                (opt.selectedOnly ? L"  (" + std::to_wstring(files.size()) + L" selected file(s))"
                                  : L"  (all files)") +
                (opt.untilVersion > 0 ? L"  -until " + std::to_wstring(opt.untilVersion) : L"") +
                (opt.allVersions ? L"  -all" : L"") + (opt.force ? L"  -force" : L""),
            kSevInfo);

    // BuildCommandLine logs the exact (password-redacted) command line when
    // the worker starts; progress and per-file messages arrive as events.
    BeginOperation(req, opt.untilVersion > 0
                            ? L"Extracting version " + std::to_wstring(opt.untilVersion) + L"..."
                            : L"Extracting...");
}

void MainWindow::OnAddRequested(const std::vector<std::wstring>& files) {
    if (!app_.backendAvailable || !app_.backend) {
        SetStatusText(L"zpaqfranz.exe not found - archive operations are disabled.");
        return;
    }
    if (app_.busy) {
        SetStatusText(L"Another operation is still running.");
        return;
    }

    std::wstring initialDir = app_.currentDir;
    if (initialDir.empty() || !DirectoryExistsW(initialDir)) {
        initialDir = (!app_.settings.lastDir.empty() && DirectoryExistsW(app_.settings.lastDir))
                         ? app_.settings.lastDir
                         : GetExeDirectory();
    }

    AddOptions opt;
    if (!PromptAdd(hwnd_, initialDir, files, opt)) {
        LogLine(L"Add operation cancelled.", kSevInfo);
        SetStatusText(L"Add cancelled.");
        return;
    }

    OpRequest req;
    req.kind = OpKind::Add;
    req.archivePath = opt.archivePath;
    req.files = opt.files;
    req.compressionLevel = opt.compressionLevel;
    req.threads = opt.threads;
    req.destPath = opt.toText;
    req.findText = opt.findText;
    req.replaceText = opt.replaceText;
    req.comment = opt.comment;
    req.passwordAes = opt.passwordAes;
    req.passwordFranzen = opt.passwordFranzen;
    if (opt.force) req.flags |= kOpForce;
    if (opt.longPath) req.flags |= kOpLongPath;
    if (opt.verbose) req.flags |= kOpVerbose;

    LogLine(L"Add to archive: " + opt.archivePath + L"  (" + std::to_wstring(opt.files.size()) +
                L" source item(s), -m" + std::to_wstring(opt.compressionLevel) +
                (opt.threads > 0 ? L", -threads " + std::to_wstring(opt.threads) : L"") +
                (opt.force ? L", -force" : L"") + (opt.longPath ? L", -longpath" : L"") +
                (opt.verbose ? L", -verbose" : L"") + L")",
            kSevInfo);

    BeginOperation(req, L"Adding to archive...");
}

void MainWindow::OnTestRequested(const std::vector<std::wstring>& files, bool allVersions) {
    if (!app_.backend) return;
    if (!app_.archive || app_.archivePath.empty()) {
        SetStatusText(L"No archive loaded.");
        return;
    }
    if (app_.busy) {
        SetStatusText(L"Another operation is still running.");
        return;
    }

    std::wstring aes, franzen;
    if (!EnsurePasswords(aes, franzen)) {
        SetStatusText(L"Test cancelled: no password provided.");
        return;
    }

    OpRequest req;
    req.kind = OpKind::Test;
    req.archivePath = app_.archivePath;
    req.files = files;
    req.allVersions = allVersions;
    req.passwordAes = aes;
    req.passwordFranzen = franzen;

    LogLine(allVersions ? L"Testing every version..." : L"Testing archive...", kSevInfo);
    BeginOperation(req, allVersions ? L"Testing every version..." : L"Testing archive...");
}

void MainWindow::DoAbort() {
    if (!app_.backend || !app_.busy) {
        SetStatusText(L"Nothing to abort.");
        return;
    }
    app_.backend->Cancel();
    LogLine(L"Abort requested, terminating zpaqfranz...", kSevWarn);
    SetStatusText(L"Aborting...");
}

void MainWindow::OnBackendEvent(BackendEvent* ev) {
    if (!ev) return;
    switch (ev->kind) {
        case BackendEventKind::Log:
            LogLine(ev->text, ev->severity);
            if (ev->severity >= kSevWarn) SetStatusText(ev->text);
            break;

        case BackendEventKind::Progress: {
            const ProgressInfo& p = ev->progress;
            if (log_) log_->SetProgress(p.percent);
            taskbar_.SetProgress(hwnd_, p.percent);
            std::wstring phase = p.phase;
            if (phase == L"dec") phase = L"reading archive";
            else if (phase == L"lst") phase = L"listing";
            else if (phase == L"ext") {
                phase = ev->op == OpKind::Extract ? L"extracting"
                        : ev->op == OpKind::Add ? L"adding"
                                                : L"testing";
            }
            else if (phase == L"prg") phase = L"per-file";
            std::wstring s = std::wstring(OpKindName(ev->op)) + L": " + std::to_wstring(p.percent) + L"%";
            if (p.filePercent >= 0) s += L"  (file " + std::to_wstring(p.filePercent) + L"%)";
            if (p.total > 0) {
                s += L"  (" + FormatSize((uint64_t)std::max<int64_t>(0, p.done)) + L" / " +
                     FormatSize((uint64_t)p.total) + L")";
            } else if (p.done > 0) {
                s += L"  (" + std::to_wstring(p.done) + L")";
            }
            if (!phase.empty()) s += L"  [" + phase + L"]";
            if (p.etaSec >= 0) s += L"  ETA " + std::to_wstring(p.etaSec) + L"s";
            SetStatusText(s);
            break;
        }

        case BackendEventKind::DataReady: {
            if (!ev->data) break;
            app_.archive = ev->data;
            app_.archivePath = ev->data->archivePath;
            if (versions_) versions_->SetArchive(app_.archive);
            if (browse_ && browse_->CurrentMode() == BrowseView::Mode::Archive) browse_->ShowArchive(app_.archive);
            wchar_t buf[512];
            swprintf(buf, 512, L"Loaded %ls: %llu file entries, %llu global versions, %lld records.",
                     FileNameOf(app_.archivePath).c_str(), (unsigned long long)ev->data->entries.size(),
                     (unsigned long long)ev->data->versions.size(), (long long)ev->data->countRecs);
            LogLine(buf, kSevInfo);
            // Reflect the loaded archive in the status bar immediately (the
            // middle pane switches from "Loading ..." to name + counts).
            UpdateStatusParts();
            UpdateCommandStates();
            break;
        }

        case BackendEventKind::Completed: {
            app_.busy = false;
            if (log_) log_->SetProgress(ev->cancelled ? 0 : 100);
            taskbar_.Clear(hwnd_);
            const std::wstring opName = OpKindName(ev->op);
            if (ev->cancelled) {
                LogLine(opName + L" cancelled.", kSevWarn);
                SetStatusText(opName + L" cancelled.");
            } else if (ev->exitCode == 0) {
                if (ev->op == OpKind::List) {
                    SetStatusText(app_.archive ? L"Ready." : L"Ready. (no listing data)");
                } else {
                    SetStatusText(opName + L" finished.");
                }
            } else {
                const std::wstring msg = opName + L" failed (exit code " + std::to_wstring(ev->exitCode) + L").";
                LogLine(msg, kSevError);
                SetStatusText(msg);
                if (ev->op == OpKind::List) {
                    // Usually a wrong password (or a damaged index): forget the
                    // cached passwords so the next Open prompts again.
                    app_.passwordAes.clear();
                    app_.passwordFranzen.clear();
                }
            }
            UpdateStatusParts();
            UpdateCommandStates();
            break;
        }

        case BackendEventKind::Failed: {
            app_.busy = false;
            if (log_) log_->SetProgress(0);
            taskbar_.Clear(hwnd_);
            LogLine(ev->text, kSevError);
            SetStatusText(ev->text);
            UpdateStatusParts();
            UpdateCommandStates();
            break;
        }
    }
}

void MainWindow::CaptureColumnWidths() {
    if (browse_ && browse_->Hwnd()) {
        HWND lv = GetDlgItem(browse_->Hwnd(), IDC_BROWSE_LIST);
        CaptureListViewColumns(lv, app_.settings.browseColW, Settings::kBrowseCols, app_.dpi);
    }
    if (versions_ && versions_->Hwnd()) {
        HWND lv = GetDlgItem(versions_->Hwnd(), IDC_VER_LIST);
        CaptureListViewColumns(lv, app_.settings.versionColW, Settings::kVersionCols, app_.dpi);
    }
}

void MainWindow::SaveWindowState() {
    if (!hwnd_) return;
    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    if (GetWindowPlacement(hwnd_, &wp)) {
        app_.settings.maximized = (wp.showCmd == SW_SHOWMAXIMIZED);
        const RECT& r = wp.rcNormalPosition;
        app_.settings.winX = r.left;
        app_.settings.winY = r.top;
        app_.settings.winW = r.right - r.left;
        app_.settings.winH = r.bottom - r.top;
    }
}

void MainWindow::DrainBackendEvents() {
    // Free every queued event payload. Called after SetNotify(nullptr, 0), so
    // no new event can be posted to this window; anything already in the queue
    // is owned by us and must be deleted.
    MSG m{};
    while (PeekMessageW(&m, hwnd_, WM_APP_BACKEND_EVENT, WM_APP_BACKEND_EVENT, PM_REMOVE)) {
        delete reinterpret_cast<BackendEvent*>(m.lParam);
    }
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
    }
    auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);
    return self->HandleMessage(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            hwnd_ = hwnd;
            return OnCreate() ? 0 : -1;

        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return DefWindowProcW(hwnd, msg, wParam, lParam);

        case WM_SIZE:
            Layout();
            return 0;

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = app_.Scale(860);
            mmi->ptMinTrackSize.y = app_.Scale(560);
            return 0;
        }

        case WM_DPICHANGED: {
            const UINT newDpi = HIWORD(wParam);
            if (newDpi >= 48 && newDpi <= 960) app_.dpi = newDpi;
            const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
            if (suggested) {
                SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                             suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
            }
            ApplyFontAndLayout();
            return 0;
        }

        case WM_COMMAND:
            OnCommand(LOWORD(wParam), HIWORD(wParam));
            return 0;

        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lParam);
            if (hdr && tab_ && hdr->hwndFrom == tab_ && hdr->code == TCN_SELCHANGE) {
                const int sel = (int)SendMessageW(tab_, TCM_GETCURSEL, 0, 0);
                if (sel >= 0) SelectTab(sel);
                return 0;
            }
            break;
        }

        case WM_INITMENUPOPUP:
            if (menu_) {
                CheckMenuItem(menu_, ID_VIEW_SHOWALL,
                              MF_BYCOMMAND | ((versions_ && versions_->ShowAll()) ? MF_CHECKED : MF_UNCHECKED));
                CheckMenuItem(menu_, ID_VIEW_BROWSE_ARCHIVE,
                              MF_BYCOMMAND |
                                  ((browse_ && browse_->CurrentMode() == BrowseView::Mode::Archive) ? MF_CHECKED
                                                                                                    : MF_UNCHECKED));
            }
            return 0;

        case WM_APP_BACKEND_EVENT: {
            auto* ev = reinterpret_cast<BackendEvent*>(lParam);
            if (ev) {
                if (!quitting_) OnBackendEvent(ev);
                delete ev;
            }
            return 0;
        }

        case WM_CLOSE:
            if (app_.busy) {
                const int r = MessageBoxW(hwnd, L"An operation is in progress. Cancel it and exit?", L"Catpaq Win32",
                                          MB_YESNO | MB_ICONQUESTION);
                if (r != IDYES) return 0;
                if (app_.backend) app_.backend->Cancel();
            }
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            quitting_ = true;
            // 1) Detach the backend first: from now on every worker Post()
            //    sees no notify window and deletes the event itself.
            if (app_.backend) {
                app_.backend->SetNotify(nullptr, 0);
                app_.backend->Cancel();
            }
            // 2) Delete events that were already queued for this window.
            DrainBackendEvents();
            // 3) Join the worker (Cancel + destructor) before saving settings.
            if (app_.backend) app_.backend.reset();
            app_.busy = false;

            CaptureColumnWidths();
            SaveWindowState();
            app_.settings.Save();

            taskbar_.Clear(hwnd);
            taskbar_.Release();
            if (menu_) {
                SetMenu(hwnd, nullptr);
                DestroyMenu(menu_);
                menu_ = nullptr;
            }
            if (accel_) {
                DestroyAcceleratorTable(accel_);
                accel_ = nullptr;
            }
            app_.log = nullptr;
            app_.status = nullptr;
            app_.commandsChanged = nullptr;
            app_.applyFontAndLayout = nullptr;
            app_.requestOpenArchive = nullptr;
            app_.requestExtract = nullptr;
            app_.requestTest = nullptr;
            app_.requestAdd = nullptr;
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace catpaq
