#include "MainWindowInternal.h"
#include <cmath>

void MainWindow::CreateToolbar() {
    m_tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
        WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        m_hwnd, nullptr, m_hInst, nullptr);

    auto addTip = [&](HWND ctrl, const wchar_t* text) {
        TOOLINFOW ti = {};
        ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        ti.hwnd = m_hwnd;
        ti.uId = reinterpret_cast<UINT_PTR>(ctrl);
        ti.lpszText = const_cast<LPWSTR>(Tr(text));      // text 는 한국어 원문 리터럴
        SendMessageW(m_tooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
        m_tips.emplace_back(ctrl, text);                  // 언어가 바뀌면 ApplyLanguage() 가 다시 갱신
    };

    int x = Sc(6);
    const int y = Sc(5);
    const int h = Sc(30);
    const int btnW = Sc(32);
    auto mkBtn = [&](int id, const wchar_t* tip, int w = 0) {
        int width = (w > 0) ? Sc(w) : btnW;
        HWND b = CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            x, y, width, h, m_hwnd, reinterpret_cast<HMENU>((INT_PTR)id), m_hInst, nullptr);
        SendMessageW(b, WM_SETFONT, (WPARAM)m_uiFont, TRUE);
        AttachFlatButtonHover(b);
        addTip(b, tip);
        x += width + Sc(2);
        return b;
    };

    // 아이콘 상단 툴바: 메뉴 / 새작업 / 저장 / 찾기 / 리스트 / 미니맵 / 설정 / 이전 차이 / 다음 차이
    m_tbMenu     = mkBtn(IDC_TB_MENU,     L"전체 메뉴");
    m_tbNewWork  = mkBtn(IDC_TB_NEWWORK,  L"새 비교 작업 시작 (Ctrl+N)");
    m_tbSave     = mkBtn(IDC_TB_SAVE,     L"수정된 파일 저장 (Ctrl+S)");
    m_tbFind     = mkBtn(IDC_TB_FIND,     L"텍스트 찾기 (Ctrl+F)");
    m_tbList     = mkBtn(IDC_TB_LIST,     L"비교 파일 리스트 패널 표시/숨기기 (Alt+1)");
    m_tbMinimap  = mkBtn(IDC_TB_MINIMAP,  L"차이 미니맵 표시/숨기기 (F3)");
    m_tbSettings = mkBtn(IDC_TB_SETTINGS, L"환경 설정 (Ctrl+,)");
    x += Sc(6);
    m_tbPrevDiff = mkBtn(IDC_TB_PREVDIFF, L"이전 차이점으로 이동 (Alt+Up)");
    m_tbNextDiff = mkBtn(IDC_TB_NEXTDIFF, L"다음 차이점으로 이동 (Alt+Down)");

    // 툴바 우측 끝 차이 블록 복사 버튼 2개 (LayoutAll에서 우측 정렬 배치)
    m_tbCopyToLeft  = mkBtn(IDC_TB_COPY_LEFT,  L"현재 차이 블록을 왼쪽으로 복사 (Alt+Left)");
    m_tbCopyToRight = mkBtn(IDC_TB_COPY_RIGHT, L"현재 차이 블록을 오른쪽으로 복사 (Alt+Right)");

    EnableWindow(m_tbSave, FALSE);
    EnableWindow(m_tbCopyToLeft, FALSE);
    EnableWindow(m_tbCopyToRight, FALSE);
}

void MainWindow::CreateWorkspace() {
    // 1. 문서 탭 바
    m_docTabBar.Create(m_hwnd, m_hInst, IDC_DOC_TABBAR, true, Sc(220));
    m_docTabBar.onSelectTab = [this](int idx) { SwitchToTab(idx); };
    m_docTabBar.onAddTab = [this]() { OpenEmptyCompareTab(); };
    m_docTabBar.onCloseTab = [this](int idx) { CmdCloseTab(idx); };
    m_docTabBar.onReorderTab = [this](int from, int to) {
        if (from < 0 || from >= (int)m_tabs.size() || to < 0 || to >= (int)m_tabs.size() || from == to) return;
        auto moved = std::move(m_tabs[from]);
        m_tabs.erase(m_tabs.begin() + from);
        m_tabs.insert(m_tabs.begin() + to, std::move(moved));
        if (m_activeTab == from) m_activeTab = to;
        else if (from < m_activeTab && to >= m_activeTab) --m_activeTab;
        else if (from > m_activeTab && to <= m_activeTab) ++m_activeTab;
        RefreshDocTabBar();
    };

    // 2. 미니맵
    m_minimap.Create(m_hwnd, m_hInst);
    m_minimap.onJumpToRow = [this](int targetRow) {
        m_splitView.JumpToRow(targetRow);
    };

    // 3. 좌우 나란히 비교 뷰
    m_splitView.Create(m_hwnd, m_hInst);
    m_splitView.onDocumentModified = [this]() {
        UpdateSaveButtonState();
        RefreshDocTabBar();
        UpdateWindowTitle();
        SyncMinimapState();
        UpdateCopyBlockButtonsState();
    };
    m_splitView.onViewChanged = [this]() {
        SyncMinimapState();
        UpdateCopyBlockButtonsState();
    };

    // 4. 도킹 가능한 리스트 사이드 패널
    DockSide listSide = (m_settings.listDockSide == 1) ? DockSide::Right : DockSide::Left;
    m_listPanel.Create(m_hwnd, m_hInst, Tr(L"리스트"), listSide, Sc(m_settings.listDockWidth));
    m_listPanel.SetIconType(DockIconType::List);
    m_listPanel.SetShowMoreButton(true);
    m_listPanel.onMoreClicked = [this](RECT btnScreenRect) {
        ShowListPanelOptionsMenu(btnScreenRect);
    };
    m_listPanel.onLayoutChanged = [this]() {
        m_settings.listDockSide = (m_listPanel.GetDockSide() == DockSide::Right) ? 1 : 0;
        LayoutAll();
        InvalidateRect(m_tbList, nullptr, FALSE);
    };
    m_listPanel.onCloseRequested = [this]() {
        InvalidateRect(m_tbList, nullptr, FALSE);
        LayoutAll();
    };
    m_listPanel.onDragMove = [this](POINT spt, DockPanel* self) {
        DockSide side = DockSide::Floating;
        RECT pr = {};
        if (ComputeDockDrop(spt, self, side, pr)) ShowDockPreview(pr);
        else HideDockPreview();
    };
    m_listPanel.onDragEnd = [this]() { HideDockPreview(); };
    m_listPanel.onDropCheck = [this](POINT spt, DockPanel* self) -> DockSide {
        HideDockPreview();
        DockSide side = DockSide::Floating;
        RECT pr = {};
        return ComputeDockDrop(spt, self, side, pr) ? side : DockSide::Floating;
    };

    m_listContainer = CreateWindowExW(0, L"1PDiffListContainer", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
        0, 0, Sc(300), Sc(500), m_listPanel.GetContentHost(), nullptr, m_hInst, this);
    m_listPanel.SetChildContent(m_listContainer);

    m_lblLeftPath = CreateWindowExW(0, L"STATIC", L"L",
        WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE, 0, 0, 18, 26, m_listContainer, nullptr, m_hInst, nullptr);
    m_editLeftPath = CreateWindowExW(0, L"EDIT", m_settings.lastLeftPath.c_str(),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        0, 0, 180, 22, m_listContainer, (HMENU)IDC_LP_EDIT_LEFT, m_hInst, nullptr);
    DragAcceptFiles(m_editLeftPath, TRUE);
    SetPropW(m_editLeftPath, L"OPD_ORIG_PROC", reinterpret_cast<HANDLE>(
        SetWindowLongPtrW(m_editLeftPath, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(DropPathEditProc))));
    m_btnPickLeft = CreateWindowExW(0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        0, 0, 30, 26, m_listContainer, (HMENU)IDC_LP_BTN_LEFT, m_hInst, nullptr);

    m_lblRightPath = CreateWindowExW(0, L"STATIC", L"R",
        WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE, 0, 0, 18, 26, m_listContainer, nullptr, m_hInst, nullptr);
    m_editRightPath = CreateWindowExW(0, L"EDIT", m_settings.lastRightPath.c_str(),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        0, 0, 180, 22, m_listContainer, (HMENU)IDC_LP_EDIT_RIGHT, m_hInst, nullptr);
    DragAcceptFiles(m_editRightPath, TRUE);
    SetPropW(m_editRightPath, L"OPD_ORIG_PROC", reinterpret_cast<HANDLE>(
        SetWindowLongPtrW(m_editRightPath, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(DropPathEditProc))));
    m_btnPickRight = CreateWindowExW(0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        0, 0, 30, 26, m_listContainer, (HMENU)IDC_LP_BTN_RIGHT, m_hInst, nullptr);

    m_btnRefreshList = CreateWindowExW(0, L"BUTTON", Tr(L"파일 비교"),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        0, 0, 120, 28, m_listContainer, (HMENU)IDC_LP_BTN_REFRESH, m_hInst, nullptr);

    m_fileListBox = CreateWindowExW(0, L"LISTBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_NOINTEGRALHEIGHT,
        0, 0, 260, 300, m_listContainer, (HMENU)IDC_LP_LISTBOX, m_hInst, nullptr);
    SendMessageW(m_fileListBox, LB_SETITEMHEIGHT, 0, Sc(28));
    SetPropW(m_fileListBox, L"OPD_ORIG_PROC", reinterpret_cast<HANDLE>(
        SetWindowLongPtrW(m_fileListBox, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(FileListSubclassProc))));

    m_listScroll.Create(m_listContainer, m_hInst);
    m_listScroll.onScrollTo = [this](int newPos) {
        SendMessageW(m_fileListBox, LB_SETTOPINDEX, (WPARAM)newPos, 0);
        SyncListScrollbar();
    };

    for (HWND h : { m_editLeftPath, m_btnPickLeft,
                    m_editRightPath, m_btnPickRight,
                    m_btnRefreshList, m_fileListBox }) {
        SendMessageW(h, WM_SETFONT, (WPARAM)m_uiFont, TRUE);
    }
    SendMessageW(m_lblLeftPath, WM_SETFONT, (WPARAM)m_uiBoldFont, TRUE);
    SendMessageW(m_lblRightPath, WM_SETFONT, (WPARAM)m_uiBoldFont, TRUE);
    AttachFlatButtonHover(m_btnPickLeft);
    AttachFlatButtonHover(m_btnPickRight);
    AttachFlatButtonHover(m_btnRefreshList);

    // 5. 찾기 팝업
    m_findDlg.Create(m_hwnd, m_hInst);
    m_findDlg.onFind = [this](const std::wstring& q, bool fwd, bool matchCase) {
        if (!m_splitView.FindTextQuery(q, fwd, matchCase)) {
            UiMessageBox(m_findDlg.GetHwnd(), Tr(L"일치하는 텍스트를 찾을 수 없습니다."), Tr(L"찾기"), MB_OK, m_settings.theme);
        }
    };
}

void MainWindow::LayoutListContainer() {
    if (!m_listContainer) return;
    RECT rc = {};
    GetClientRect(m_listContainer, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    const int pad = Sc(8);
    const int tagW = Sc(16);
    const int tagGap = Sc(4);
    const int editX = pad + tagW + tagGap;
    const int btnW = Sc(30);
    const int gap = Sc(4);
    int editW = (std::max)(Sc(60), w - editX - pad - btnW - gap);

    int y = Sc(8);
    MoveWindow(m_lblLeftPath, pad, y, tagW, Sc(26), TRUE);
    MoveWindow(m_editLeftPath, editX + Sc(3), y + Sc(3), editW - Sc(6), Sc(20), TRUE);
    MoveWindow(m_btnPickLeft, editX + editW + gap, y, btnW, Sc(26), TRUE);
    y += Sc(32);

    MoveWindow(m_lblRightPath, pad, y, tagW, Sc(26), TRUE);
    MoveWindow(m_editRightPath, editX + Sc(3), y + Sc(3), editW - Sc(6), Sc(20), TRUE);
    MoveWindow(m_btnPickRight, editX + editW + gap, y, btnW, Sc(26), TRUE);
    y += Sc(34);

    MoveWindow(m_btnRefreshList, pad, y, w - pad * 2, Sc(28), TRUE);
    y += Sc(36);

    int scrollW = Sc(12);
    int listH = (std::max)(Sc(40), h - y);
    MoveWindow(m_fileListBox, 0, y, (std::max)(Sc(40), w - scrollW), listH, TRUE);
    MoveWindow(m_listScroll.GetHwnd(), w - scrollW, y, scrollW, listH, TRUE);
    SyncListScrollbar();
    InvalidateRect(m_listContainer, nullptr, TRUE);
}

void MainWindow::LayoutAll() {
    if (!m_hwnd) return;
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int tbH = Sc(kToolbarHeight);
    int tabH = Sc(kTabBarHeight);

    

    int bodyTop = tbH;
    int bodyH = (std::max)(0, h - bodyTop);
    int centerLeft = 0;
    int centerRight = w;

    if (m_listPanel.IsVisible() && m_listPanel.GetDockSide() != DockSide::Floating) {
        int pw = (std::min)(m_listPanel.GetWidth(), (std::max)(Sc(220), w / 2));
        if (m_listPanel.GetDockSide() == DockSide::Left) {
            RECT pr = { 0, bodyTop, pw, bodyTop + bodyH };
            m_listPanel.LayoutDocked(pr);
            centerLeft = pw;
        } else {
            RECT pr = { w - pw, bodyTop, w, bodyTop + bodyH };
            m_listPanel.LayoutDocked(pr);
            centerRight = w - pw;
        }
    }

    // 미니맵: 리스트 패널 활성화 시 그 오른쪽에 배치
    if (m_minimap.IsVisible() && m_minimap.GetHwnd()) {
        int minimapW = Sc(40);
        MoveWindow(m_minimap.GetHwnd(), centerLeft, bodyTop, minimapW, bodyH, TRUE);
        centerLeft += minimapW;
    }

    int centerW = (std::max)(0, centerRight - centerLeft);
    if (m_docTabBar.GetHwnd()) {
        MoveWindow(m_docTabBar.GetHwnd(), centerLeft, bodyTop, centerW, tabH, TRUE);
    }
    if (m_splitView.GetHwnd()) {
        MoveWindow(m_splitView.GetHwnd(), centerLeft, bodyTop + tabH, centerW, (std::max)(0, bodyH - tabH), TRUE);
    }
}

void MainWindow::DrawToolbarIcon(const DRAWITEMSTRUCT* dis) {
    ThemeColors c = GetThemeColors(m_settings.theme);
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int cx = (rc.left + rc.right) / 2;
    int cy = (rc.top + rc.bottom) / 2;

    bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    COLORREF iconCol = disabled ? c.textSecondary : c.textPrimary;

    int penW = (std::max)(1, Sc(1));
    HPEN pen = CreatePen(PS_SOLID, penW, iconCol);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    SetBkMode(hdc, TRANSPARENT);

    switch (dis->CtlID) {
    case IDC_TB_MENU: {
        for (int dy : { -Sc(4), 0, Sc(4) }) {
            MoveToEx(hdc, cx - Sc(6), cy + dy, nullptr);
            LineTo(hdc, cx + Sc(7), cy + dy);
        }
        break;
    }
    case IDC_TB_NEWWORK: {
        POINT pts[] = {
            { cx - Sc(5), cy - Sc(7) }, { cx + Sc(2), cy - Sc(7) }, { cx + Sc(6), cy - Sc(3) },
            { cx + Sc(6), cy + Sc(7) }, { cx - Sc(5), cy + Sc(7) }, { cx - Sc(5), cy - Sc(7) }
        };
        Polyline(hdc, pts, 6);
        MoveToEx(hdc, cx + Sc(2), cy - Sc(7), nullptr);
        LineTo(hdc, cx + Sc(2), cy - Sc(3));
        LineTo(hdc, cx + Sc(6), cy - Sc(3));
        break;
    }
    case IDC_TB_SAVE: {
        Rectangle(hdc, cx - Sc(6), cy - Sc(6), cx + Sc(7), cy + Sc(7));
        Rectangle(hdc, cx - Sc(3), cy - Sc(6), cx + Sc(4), cy - Sc(1));
        Rectangle(hdc, cx - Sc(3), cy + Sc(2), cx + Sc(4), cy + Sc(7));
        break;
    }
    case IDC_TB_FIND: {
        Ellipse(hdc, cx - Sc(6), cy - Sc(6), cx + Sc(3), cy + Sc(3));
        MoveToEx(hdc, cx + Sc(2), cy + Sc(2), nullptr);
        LineTo(hdc, cx + Sc(7), cy + Sc(7));
        break;
    }
    case IDC_TB_LIST: {
        Rectangle(hdc, cx - Sc(6), cy - Sc(6), cx + Sc(7), cy + Sc(7));
        MoveToEx(hdc, cx - Sc(1), cy - Sc(6), nullptr);
        LineTo(hdc, cx - Sc(1), cy + Sc(7));
        for (int dy : { -Sc(3), 0, Sc(3) }) {
            MoveToEx(hdc, cx - Sc(4), cy + dy, nullptr);
            LineTo(hdc, cx - Sc(2), cy + dy);
        }
        break;
    }
    case IDC_TB_MINIMAP: {
        Rectangle(hdc, cx - Sc(5), cy - Sc(6), cx + Sc(6), cy + Sc(7));
        MoveToEx(hdc, cx - Sc(2), cy - Sc(3), nullptr);
        LineTo(hdc, cx + Sc(3), cy - Sc(3));
        MoveToEx(hdc, cx - Sc(2), cy, nullptr);
        LineTo(hdc, cx + Sc(3), cy);
        MoveToEx(hdc, cx - Sc(2), cy + Sc(3), nullptr);
        LineTo(hdc, cx + Sc(3), cy + Sc(3));
        break;
    }
    case IDC_TB_PREVDIFF: {
        MoveToEx(hdc, cx, cy - Sc(5), nullptr);
        LineTo(hdc, cx, cy + Sc(6));
        MoveToEx(hdc, cx - Sc(4), cy - Sc(1), nullptr);
        LineTo(hdc, cx, cy - Sc(5));
        LineTo(hdc, cx + Sc(5), cy);
        break;
    }
    case IDC_TB_NEXTDIFF: {
        MoveToEx(hdc, cx, cy - Sc(5), nullptr);
        LineTo(hdc, cx, cy + Sc(6));
        MoveToEx(hdc, cx - Sc(4), cy + Sc(2), nullptr);
        LineTo(hdc, cx, cy + Sc(6));
        LineTo(hdc, cx + Sc(5), cy + Sc(1));
        break;
    }
    case IDC_TB_COPY_LEFT: {
        // |<- (오른쪽 블록을 왼쪽으로 복사)
        MoveToEx(hdc, cx - Sc(6), cy - Sc(5), nullptr);
        LineTo(hdc, cx - Sc(6), cy + Sc(6));
        MoveToEx(hdc, cx - Sc(3), cy, nullptr);
        LineTo(hdc, cx + Sc(6), cy);
        MoveToEx(hdc, cx + Sc(1), cy - Sc(4), nullptr);
        LineTo(hdc, cx - Sc(3), cy);
        LineTo(hdc, cx + Sc(1), cy + Sc(4));
        break;
    }
    case IDC_TB_COPY_RIGHT: {
        // ->| (왼쪽 블록을 오른쪽으로 복사)
        MoveToEx(hdc, cx + Sc(6), cy - Sc(5), nullptr);
        LineTo(hdc, cx + Sc(6), cy + Sc(6));
        MoveToEx(hdc, cx - Sc(6), cy, nullptr);
        LineTo(hdc, cx + Sc(3), cy);
        MoveToEx(hdc, cx - Sc(1), cy - Sc(4), nullptr);
        LineTo(hdc, cx + Sc(3), cy);
        LineTo(hdc, cx - Sc(1), cy + Sc(4));
        break;
    }
    case IDC_TB_SETTINGS: {
        Ellipse(hdc, cx - Sc(5), cy - Sc(5), cx + Sc(6), cy + Sc(6));
        Ellipse(hdc, cx - Sc(2), cy - Sc(2), cx + Sc(3), cy + Sc(3));
        const double pi = 3.14159265358979;
        const double dpiScale = UiDpi() / 96.0;
        for (int i = 0; i < 8; ++i) {
            double ang = i * (pi / 4.0);
            int x1 = cx + (int)std::lround(std::cos(ang) * Sc(5.0));
            int y1 = cy + (int)std::lround(std::sin(ang) * Sc(5.0));
            int x2 = cx + (int)std::lround(std::cos(ang) * Sc(7.5));
            int y2 = cy + (int)std::lround(std::sin(ang) * Sc(7.5));
            MoveToEx(hdc, x1, y1, nullptr);
            LineTo(hdc, x2, y2);
        }
        break;
    }
    default:
        break;
    }

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}
