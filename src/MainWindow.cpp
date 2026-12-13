#include "MainWindowInternal.h"
#include "Settings.h"
#include "../res/resource.h"

namespace {
const wchar_t* kMainWndClass = L"1PDiffMainWindow";
const wchar_t* kDockPreviewClass = L"1PDiffDockPreview";

LRESULT CALLBACK DockPreviewProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc = {};
        GetClientRect(hwnd, &rc);
        HBRUSH br = CreateSolidBrush(RGB(0, 122, 204));
        FillRect(hdc, &rc, br);
        DeleteObject(br);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
} // namespace

bool MainWindow::Create(HINSTANCE hInst, int nCmdShow) {
    m_hInst = hInst;
    m_settings.Load(GetSettingsFilePath());
    UiSetLanguage(m_settings.language);       // 이후 모든 Tr() 이 선택한 언어를 따른다

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    wc.lpszClassName = kMainWndClass;
    wc.style = CS_HREDRAW | CS_VREDRAW;
    RegisterClassExW(&wc);

    WNDCLASSEXW lwc = {};
    lwc.cbSize = sizeof(lwc);
    lwc.lpfnWndProc = ListContainerProc;
    lwc.hInstance = hInst;
    lwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    lwc.lpszClassName = L"1PDiffListContainer";
    lwc.style = CS_HREDRAW | CS_VREDRAW;
    RegisterClassExW(&lwc);

    WNDCLASSEXW pwc = {};
    pwc.cbSize = sizeof(pwc);
    pwc.lpfnWndProc = DockPreviewProc;
    pwc.hInstance = hInst;
    pwc.lpszClassName = kDockPreviewClass;
    RegisterClassExW(&pwc);

    m_uiFont = CreateFontW(-Sc(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"맑은 고딕");
    m_uiBoldFont = CreateFontW(-Sc(13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"맑은 고딕");

    int winX = CW_USEDEFAULT, winY = CW_USEDEFAULT;
    int winW = Sc(m_settings.winW), winH = Sc(m_settings.winH);
    if (m_settings.hasWindowPlacement && m_settings.winW >= 400 && m_settings.winH >= 300) {
        winX = m_settings.winX;
        winY = m_settings.winY;
        winW = m_settings.winW;
        winH = m_settings.winH;
    }

    m_hwnd = CreateWindowExW(0, kMainWndClass, L"1P Diff",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        winX, winY, winW, winH,
        nullptr, nullptr, hInst, this);
    if (!m_hwnd) return false;

    CreateToolbar();
    CreateWorkspace();

    m_minimap.SetVisible(m_settings.showMinimap);
    m_splitView.SetFontSpec(m_settings.defaultFontName, m_settings.defaultFontSize);
    m_splitView.SetDiffColors(
        m_settings.EffectiveAddedColor(),
        m_settings.EffectiveDeletedColor(),
        m_settings.EffectiveModifiedColor());
    m_minimap.SetDiffColors(
        m_settings.EffectiveAddedColor(),
        m_settings.EffectiveDeletedColor(),
        m_settings.EffectiveModifiedColor());
    m_splitView.SetOptions(
        m_settings.showLineNumbers,
        m_settings.syncScroll,
        m_settings.ignoreCase,
        m_settings.ignoreWhitespace);

    ApplyTheme();
    LayoutAll();
    RefreshDocTabBar();
    UpdateCopyBlockButtonsState();

    if (m_settings.hasWindowPlacement && m_settings.winMaximized) {
        ShowWindow(m_hwnd, SW_SHOWMAXIMIZED);
    } else {
        ShowWindow(m_hwnd, nCmdShow);
    }
    UpdateWindow(m_hwnd);

    if (!m_settings.lastLeftPath.empty() && !m_settings.lastRightPath.empty()) {
        RefreshFileList();
    }
    if (m_tabs.empty()) {
        OpenEmptyCompareTab();
    }
    return true;
}

void MainWindow::ApplyTheme() {
    ThemeColors c = GetThemeColors(m_settings.theme);
    if (m_toolbarBrush) DeleteObject(m_toolbarBrush);
    if (m_panelBrush) DeleteObject(m_panelBrush);
    if (m_editBrush) DeleteObject(m_editBrush);
    m_toolbarBrush = CreateSolidBrush(c.bgToolbar);
    m_panelBrush = CreateSolidBrush(c.bgPanel);
    m_editBrush = CreateSolidBrush(c.bgControl);

    ApplyWindowDarkTitleBar(m_hwnd, m_settings.theme);
    m_docTabBar.SetTheme(m_settings.theme);
    m_listPanel.SetTheme(m_settings.theme);
    m_listScroll.SetTheme(m_settings.theme);
    m_minimap.SetTheme(m_settings.theme);
    m_minimap.SetDiffColors(
        m_settings.EffectiveAddedColor(),
        m_settings.EffectiveDeletedColor(),
        m_settings.EffectiveModifiedColor());
    m_splitView.SetTheme(m_settings.theme);
    m_findDlg.SetTheme(m_settings.theme);

    RedrawWindow(m_hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

bool MainWindow::HandleShortcutMessage(const MSG& msg) {
    if (msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN) return false;
    UINT vk = (UINT)msg.wParam;
    if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN) return false;

    UINT mods = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000) mods |= MOD_CONTROL;
    if (GetKeyState(VK_MENU) & 0x8000)    mods |= MOD_ALT;
    if (GetKeyState(VK_SHIFT) & 0x8000)   mods |= MOD_SHIFT;

    ActionId action;
    if (m_settings.MatchAction(mods, vk, action)) {
        ExecuteAction(action);
        return true;
    }
    return false;
}

void MainWindow::ExecuteAction(ActionId action) {
    switch (action) {
    case ActionId::NewWorkspace:     CmdNewWorkspace(); break;
    case ActionId::SaveFile:         CmdSaveActive(); break;
    case ActionId::SaveAll:          SaveAllDirtyTabs(); break;
    case ActionId::Find:             CmdFind(); break;
    case ActionId::ToggleList:       CmdToggleListPanel(); break;
    case ActionId::ToggleMinimap:    CmdToggleMinimap(); break;
    case ActionId::RefreshList:      RefreshFileList(); break;
    case ActionId::PrevDiff:         m_splitView.NavigateDiff(false); break;
    case ActionId::NextDiff:         m_splitView.NavigateDiff(true); break;
    case ActionId::CopyBlockToRight: CmdCopyBlockToRight(); break;
    case ActionId::CopyBlockToLeft:  CmdCopyBlockToLeft(); break;
    case ActionId::OpenSettings:     CmdOpenSettings(); break;
    case ActionId::CloseTab:         CmdCloseTab(m_activeTab); break;
    case ActionId::CloseAll:         CmdCloseAllTabs(); break;
    default: break;
    }
}

bool MainWindow::ComputeDockDrop(POINT screenPt, DockPanel*, DockSide& outSide, RECT& outPreviewRect) const {
    RECT wr = {};
    GetWindowRect(m_hwnd, &wr);
    int w = wr.right - wr.left;
    if (w <= 0) return false;
    if (screenPt.y < wr.top || screenPt.y > wr.bottom) return false;
    int edge = Sc(80);
    if (screenPt.x >= wr.left && screenPt.x <= wr.left + edge) {
        outSide = DockSide::Left;
        outPreviewRect = { wr.left + 8, wr.top + Sc(kToolbarHeight) + 32, wr.left + Sc(280), wr.bottom - 8 };
        return true;
    }
    if (screenPt.x <= wr.right && screenPt.x >= wr.right - edge) {
        outSide = DockSide::Right;
        outPreviewRect = { wr.right - Sc(280), wr.top + Sc(kToolbarHeight) + 32, wr.right - 8, wr.bottom - 8 };
        return true;
    }
    return false;
}

void MainWindow::ShowDockPreview(const RECT& screenRect) {
    if (!m_dockPreviewWnd) {
        m_dockPreviewWnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT,
            kDockPreviewClass, L"", WS_POPUP,
            0, 0, 10, 10, m_hwnd, nullptr, m_hInst, nullptr);
        if (m_dockPreviewWnd) SetLayeredWindowAttributes(m_dockPreviewWnd, 0, 90, LWA_ALPHA);
    }
    if (m_dockPreviewWnd) {
        SetWindowPos(m_dockPreviewWnd, HWND_TOPMOST,
            screenRect.left, screenRect.top,
            screenRect.right - screenRect.left, screenRect.bottom - screenRect.top,
            SWP_SHOWWINDOW | SWP_NOACTIVATE);
    }
}

void MainWindow::HideDockPreview() {
    if (m_dockPreviewWnd) ShowWindow(m_dockPreviewWnd, SW_HIDE);
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        LayoutAll();
        return 0;
    case WM_SETTINGCHANGE:
        InvalidateThemeCache();
        if (m_settings.theme == AppTheme::System) ApplyTheme();
        return 0;
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wp;
        RECT rc = {};
        GetClientRect(m_hwnd, &rc);
        ThemeColors c = GetThemeColors(m_settings.theme);

        RECT tbRc = { 0, 0, rc.right, Sc(kToolbarHeight) };
        FillRect(hdc, &tbRc, m_toolbarBrush);

        HPEN pen = CreatePen(PS_SOLID, 1, c.border);
        HPEN oldP = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, 0, Sc(kToolbarHeight) - 1, nullptr);
        LineTo(hdc, rc.right, Sc(kToolbarHeight) - 1);
        SelectObject(hdc, oldP);
        DeleteObject(pen);

        RECT bodyRc = { 0, Sc(kToolbarHeight), rc.right, rc.bottom };
        HBRUSH mainBr = CreateSolidBrush(c.bgMain);
        FillRect(hdc, &bodyRc, mainBr);
        DeleteObject(mainBr);
        return 1;
    }
    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (dis && dis->CtlType == ODT_BUTTON) {
            bool active = (dis->CtlID == IDC_TB_LIST && m_listPanel.IsVisible()) ||
                          (dis->CtlID == IDC_TB_MINIMAP && m_minimap.IsVisible());
            DrawFlatButtonBase(dis, m_settings.theme, false, true, active);
            DrawToolbarIcon(dis);
            return TRUE;
        }
        break;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        switch (id) {
        case IDC_TB_MENU:       ShowMainMenu(); return 0;
        case IDC_TB_NEWWORK:    CmdNewWorkspace(); return 0;
        case IDC_TB_SAVE:       CmdSaveActive(); return 0;
        case IDC_TB_FIND:       CmdFind(); return 0;
        case IDC_TB_LIST:       CmdToggleListPanel(); return 0;
        case IDC_TB_MINIMAP:    CmdToggleMinimap(); return 0;
        case IDC_TB_SETTINGS:   CmdOpenSettings(); return 0;
        case IDC_TB_PREVDIFF:   m_splitView.NavigateDiff(false); return 0;
        case IDC_TB_NEXTDIFF:   m_splitView.NavigateDiff(true); return 0;
        case IDC_TB_COPY_LEFT:  CmdCopyBlockToLeft(); return 0;
        case IDC_TB_COPY_RIGHT: CmdCopyBlockToRight(); return 0;
        }
        break;
    }
    case WM_CLOSE: {
        if (!CmdCloseAllTabs()) return 0;

        WINDOWPLACEMENT wpInfo = { sizeof(wpInfo) };
        if (GetWindowPlacement(m_hwnd, &wpInfo)) {
            m_settings.hasWindowPlacement = true;
            m_settings.winX = wpInfo.rcNormalPosition.left;
            m_settings.winY = wpInfo.rcNormalPosition.top;
            m_settings.winW = wpInfo.rcNormalPosition.right - wpInfo.rcNormalPosition.left;
            m_settings.winH = wpInfo.rcNormalPosition.bottom - wpInfo.rcNormalPosition.top;
            m_settings.winMaximized = (wpInfo.showCmd == SW_SHOWMAXIMIZED);
        }
        auto readEdit = [](HWND h) {
            int len = GetWindowTextLengthW(h);
            std::wstring s(len, 0);
            if (len > 0) GetWindowTextW(h, &s[0], len + 1);
            return s;
        };
        m_settings.lastLeftPath = readEdit(m_editLeftPath);
        m_settings.lastRightPath = readEdit(m_editRightPath);
        m_settings.listDockWidth = MulDiv(m_listPanel.GetWidth(), 96, UiDpi());
        m_settings.showMinimap = m_minimap.IsVisible();
        m_settings.Save(GetSettingsFilePath());
        DestroyWindow(m_hwnd);
        return 0;
    }
    case WM_DESTROY:
        if (m_dockPreviewWnd) { DestroyWindow(m_dockPreviewWnd); m_dockPreviewWnd = nullptr; }
        if (m_uiFont) { DeleteObject(m_uiFont); m_uiFont = nullptr; }
        if (m_uiBoldFont) { DeleteObject(m_uiBoldFont); m_uiBoldFont = nullptr; }
        if (m_toolbarBrush) { DeleteObject(m_toolbarBrush); m_toolbarBrush = nullptr; }
        if (m_panelBrush) { DeleteObject(m_panelBrush); m_panelBrush = nullptr; }
        if (m_editBrush) { DeleteObject(m_editBrush); m_editBrush = nullptr; }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(m_hwnd, msg, wp, lp);
}
