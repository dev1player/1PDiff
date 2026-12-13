#include "MainWindowInternal.h"

void MainWindow::RefreshDocTabBar() {
    std::vector<TabItemInfo> items;
    items.reserve(m_tabs.size());
    for (const auto& t : m_tabs) {
        TabItemInfo info;
        size_t slash = t->item.relPath.find_last_of(L"/\\");
        info.title = (slash == std::wstring::npos) ? t->item.relPath : t->item.relPath.substr(slash + 1);
        info.modified = t->IsDirty();
        items.push_back(std::move(info));
    }
    m_docTabBar.SetTabs(items, m_activeTab);
}

void MainWindow::UpdateSaveButtonState() {
    bool canSave = (m_activeTab >= 0 && m_activeTab < (int)m_tabs.size() && m_tabs[m_activeTab]->IsDirty());
    if (m_tbSave) {
        EnableWindow(m_tbSave, canSave ? TRUE : FALSE);
        InvalidateRect(m_tbSave, nullptr, FALSE);
    }
}

void MainWindow::UpdateCopyBlockButtonsState() {
    bool canCopy = m_splitView.CanCopyCurrentDiffBlock();
    if (m_tbCopyToLeft) {
        EnableWindow(m_tbCopyToLeft, canCopy ? TRUE : FALSE);
        InvalidateRect(m_tbCopyToLeft, nullptr, FALSE);
    }
    if (m_tbCopyToRight) {
        EnableWindow(m_tbCopyToRight, canCopy ? TRUE : FALSE);
        InvalidateRect(m_tbCopyToRight, nullptr, FALSE);
    }
}

void MainWindow::SyncMinimapState() {
    DiffDocumentTab* doc = (m_activeTab >= 0 && m_activeTab < (int)m_tabs.size()) ? m_tabs[m_activeTab].get() : nullptr;
    m_minimap.SetDocument(doc);
    int firstRow = 0, visRows = 1;
    m_splitView.GetVisibleRowRange(firstRow, visRows);
    m_minimap.SetViewport(firstRow, visRows);
}

void MainWindow::UpdateWindowTitle() {
    std::wstring title = L"1P Diff";
    if (m_activeTab >= 0 && m_activeTab < (int)m_tabs.size()) {
        title += L" - " + m_tabs[m_activeTab]->item.relPath;
        if (m_tabs[m_activeTab]->IsDirty()) title += L" *";
    }
    SetWindowTextW(m_hwnd, title.c_str());
}

void MainWindow::SwitchToTab(int idx) {
    if (idx < 0 || idx >= (int)m_tabs.size()) {
        m_activeTab = -1;
        m_splitView.SetDocument(nullptr);
    } else {
        m_activeTab = idx;
        m_splitView.SetDocument(m_tabs[m_activeTab].get());
    }
    RefreshDocTabBar();
    UpdateSaveButtonState();
    UpdateCopyBlockButtonsState();
    SyncMinimapState();
    UpdateWindowTitle();
}

void MainWindow::OpenFileItemInTab(int visibleIdx) {
    if (visibleIdx < 0 || visibleIdx >= (int)m_visibleFileIndices.size()) return;
    int realIdx = m_visibleFileIndices[visibleIdx];
    const DiffFileItem& item = m_allScannedFiles[realIdx];

    // 이미 같은 파일이 열려 있으면 해당 탭으로 전환
    for (int i = 0; i < (int)m_tabs.size(); ++i) {
        if (m_tabs[i]->item.relPath == item.relPath &&
            m_tabs[i]->item.leftSource.displayPath == item.leftSource.displayPath &&
            m_tabs[i]->item.rightSource.displayPath == item.rightSource.displayPath) {
            SwitchToTab(i);
            SetFocus(m_splitView.GetHwnd());
            return;
        }
    }

    auto tab = std::make_unique<DiffDocumentTab>();
    tab->item = item;

    if (item.leftSource.Exists()) {
        LoadedTextFile lf = LoadTextFromSource(item.leftSource);
        if (lf.loaded && !lf.isBinary) {
            tab->leftExists = true;
            tab->leftEncoding = lf.encoding;
            tab->leftLines = std::move(lf.lines);
        }
    }
    if (item.rightSource.Exists()) {
        LoadedTextFile rf = LoadTextFromSource(item.rightSource);
        if (rf.loaded && !rf.isBinary) {
            tab->rightExists = true;
            tab->rightEncoding = rf.encoding;
            tab->rightLines = std::move(rf.lines);
        }
    }

    tab->diff = ComputeSideBySideDiff(
        tab->leftLines, tab->rightLines,
        tab->rightExists, tab->leftExists,
        m_settings.ignoreCase, m_settings.ignoreWhitespace);

    // 수정하지 않은 empty 탭이 있으면 닫고 그 자리에 열고, 수정 중이면 새 탭으로 연다
    if (m_activeTab >= 0 && m_activeTab < (int)m_tabs.size() &&
        m_tabs[m_activeTab]->isEmptyScratch && !m_tabs[m_activeTab]->IsDirty()) {
        m_tabs[m_activeTab] = std::move(tab);
        SwitchToTab(m_activeTab);
        SetFocus(m_splitView.GetHwnd());
        return;
    }
    for (int i = 0; i < (int)m_tabs.size(); ++i) {
        if (m_tabs[i]->isEmptyScratch && !m_tabs[i]->IsDirty()) {
            m_tabs.erase(m_tabs.begin() + i);
            if (m_activeTab > i) --m_activeTab;
            break;
        }
    }

    m_tabs.push_back(std::move(tab));
    SwitchToTab((int)m_tabs.size() - 1);
    SetFocus(m_splitView.GetHwnd());
}

void MainWindow::OpenEmptyCompareTab() {
    int num = 1;
    while (true) {
        std::wstring cand = L"empty" + std::to_wstring(num);
        bool exists = false;
        for (const auto& t : m_tabs) {
            if (_wcsicmp(t->item.relPath.c_str(), cand.c_str()) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists) break;
        ++num;
    }

    auto tab = std::make_unique<DiffDocumentTab>();
    tab->isEmptyScratch = true;
    tab->item.relPath = L"empty" + std::to_wstring(num);
    tab->leftExists = true;
    tab->rightExists = true;
    tab->leftLines = { L"" };
    tab->rightLines = { L"" };
    tab->activeSide = 0;
    tab->caretRow = 0;
    tab->caretCol = 0;
    tab->anchorRow = 0;
    tab->anchorCol = 0;
    tab->diff = ComputeSideBySideDiff(
        tab->leftLines, tab->rightLines,
        true, true,
        m_settings.ignoreCase, m_settings.ignoreWhitespace);

    m_tabs.push_back(std::move(tab));
    SwitchToTab((int)m_tabs.size() - 1);
    if (m_splitView.GetHwnd()) {
        SetFocus(m_splitView.GetHwnd());
    }
}

bool MainWindow::SaveTabAt(int idx) {
    if (idx < 0 || idx >= (int)m_tabs.size()) return true;
    DiffDocumentTab& tab = *m_tabs[idx];
    if (!tab.IsDirty()) return true;

    auto saveSide = [&](bool isRight) -> bool {
        bool& modFlag = isRight ? tab.rightModified : tab.leftModified;
        if (!modFlag) return true;
        FileSource& src = isRight ? tab.item.rightSource : tab.item.leftSource;
        const auto& lines = isRight ? tab.rightLines : tab.leftLines;
        TextEncoding enc = isRight ? tab.rightEncoding : tab.leftEncoding;

        std::wstring targetPath;
        if (src.kind == SourceKind::FileSystem && !src.containerPath.empty()) {
            targetPath = src.containerPath;
        } else {
            // ZIP 내부 파일이나 새 파일인 경우 디스크 경로로 저장
            wchar_t fileBuf[MAX_PATH] = {};
            size_t slash = tab.item.relPath.find_last_of(L"/\\");
            std::wstring defName = (slash == std::wstring::npos) ? tab.item.relPath : tab.item.relPath.substr(slash + 1);
            wcsncpy_s(fileBuf, defName.c_str(), MAX_PATH - 1);

            OPENFILENAMEW ofn = {};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = m_hwnd;
            const std::wstring filter = std::wstring(Tr(L"모든 파일 (*.*)")) + L'\0' + L"*.*" + L'\0';   // 끝은 이중 NUL
    ofn.lpstrFilter = filter.c_str();
            ofn.lpstrFile = fileBuf;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
            if (!GetSaveFileNameW(&ofn)) return false;
            targetPath = fileBuf;
            src.kind = SourceKind::FileSystem;
            src.containerPath = targetPath;
            src.displayPath = targetPath;
        }

        if (!SaveTextToFile(targetPath, lines, enc)) {
            UiMessageBox(m_hwnd, Tr(L"파일을 저장할 수 없습니다."), Tr(L"저장 오류"), MB_OK, m_settings.theme);
            return false;
        }
        modFlag = false;
        return true;
    };

    if (!saveSide(false)) return false;
    if (!saveSide(true)) return false;

    if (idx == m_activeTab) {
        UpdateSaveButtonState();
        UpdateWindowTitle();
        InvalidateRect(m_splitView.GetHwnd(), nullptr, FALSE);
    }
    RefreshDocTabBar();
    return true;
}

bool MainWindow::SaveAllDirtyTabs() {
    for (int i = 0; i < (int)m_tabs.size(); ++i) {
        if (m_tabs[i]->IsDirty()) {
            if (!SaveTabAt(i)) return false;
        }
    }
    return true;
}

bool MainWindow::ConfirmCloseTab(int idx) {
    if (idx < 0 || idx >= (int)m_tabs.size()) return true;
    if (!m_tabs[idx]->IsDirty()) return true;

    SwitchToTab(idx);
    std::wstring msg = L"'" + m_tabs[idx]->item.relPath + Tr(L"' 파일의 변경 내용을 저장하시겠습니까?");
    int r = UiMessageBox(m_hwnd, msg.c_str(), L"1P Diff", MB_YESNOCANCEL, m_settings.theme);
    if (r == IDYES) return SaveTabAt(idx);
    if (r == IDNO) return true;
    return false;
}

void MainWindow::CmdCloseTab(int idx) {
    if (idx < 0 || idx >= (int)m_tabs.size()) return;
    if (!ConfirmCloseTab(idx)) return;

    m_tabs.erase(m_tabs.begin() + idx);
    if (m_tabs.empty()) {
        SwitchToTab(-1);
    } else if (m_activeTab >= (int)m_tabs.size()) {
        SwitchToTab((int)m_tabs.size() - 1);
    } else {
        SwitchToTab(m_activeTab);
    }
}

bool MainWindow::CmdCloseAllTabs() {
    for (int i = (int)m_tabs.size() - 1; i >= 0; --i) {
        if (!ConfirmCloseTab(i)) return false;
        m_tabs.erase(m_tabs.begin() + i);
    }
    SwitchToTab(-1);
    return true;
}

void MainWindow::CmdSaveActive() {
    if (m_activeTab >= 0 && m_activeTab < (int)m_tabs.size() && m_tabs[m_activeTab]->IsDirty()) {
        SaveTabAt(m_activeTab);
    }
}

void MainWindow::CmdNewWorkspace() {
    // 1. 작업 중인 수정된 탭이 있으면 저장 여부 먼저 확인
    bool anyDirty = false;
    for (const auto& t : m_tabs) {
        if (t->IsDirty()) { anyDirty = true; break; }
    }
    if (anyDirty) {
        int r = UiMessageBox(m_hwnd,
            Tr(L"수정된 내용이 있습니다. 저장한 후 새 작업을 시작하시겠습니까?"),
            Tr(L"새 작업"), MB_YESNOCANCEL, m_settings.theme);
        if (r == IDCANCEL) return;
        if (r == IDYES && !SaveAllDirtyTabs()) return;
    }

    // 2. 다이얼로그용 기존 경로는 보존하되, 리스트 패널 상단 경로 입력칸은 비움
    auto readEdit = [](HWND h) {
        int len = GetWindowTextLengthW(h);
        std::wstring s(len, 0);
        if (len > 0) GetWindowTextW(h, &s[0], len + 1);
        return s;
    };
    std::wstring leftP = readEdit(m_editLeftPath);
    std::wstring rightP = readEdit(m_editRightPath);
    if (leftP.empty()) leftP = m_settings.lastLeftPath;
    if (rightP.empty()) rightP = m_settings.lastRightPath;

    SetWindowTextW(m_editLeftPath, L"");
    SetWindowTextW(m_editRightPath, L"");
    m_settings.lastLeftPath.clear();
    m_settings.lastRightPath.clear();

    // 3. 기존 탭 및 리스트 초기화 후 기본 빈 비교 탭(empty1) 자동 생성
    m_tabs.clear();
    SwitchToTab(-1);
    m_allScannedFiles.clear();
    m_visibleFileIndices.clear();
    SendMessageW(m_fileListBox, LB_RESETCONTENT, 0, 0);
    UpdateListTitle();
    SyncListScrollbar();
    OpenEmptyCompareTab();

    // 4. 새 비교 경로 지정 대화상자 표시
    NewCompareDialog dlg;
    if (dlg.ShowModal(m_hwnd, m_settings.theme, leftP, rightP)) {
        SetWindowTextW(m_editLeftPath, leftP.c_str());
        SetWindowTextW(m_editRightPath, rightP.c_str());
        if (!m_listPanel.IsVisible()) {
            m_listPanel.SetVisible(true);
            LayoutAll();
        }
        RefreshFileList();
    }
    if (m_splitView.GetHwnd()) {
        SetFocus(m_splitView.GetHwnd());
    }
}

void MainWindow::CmdFind() {
    m_findDlg.Show();
}

void MainWindow::CmdToggleListPanel() {
    m_listPanel.SetVisible(!m_listPanel.IsVisible());
    InvalidateRect(m_tbList, nullptr, FALSE);
    LayoutAll();
}

void MainWindow::CmdToggleMinimap() {
    m_minimap.SetVisible(!m_minimap.IsVisible());
    m_settings.showMinimap = m_minimap.IsVisible();
    InvalidateRect(m_tbMinimap, nullptr, FALSE);
    LayoutAll();
    SyncMinimapState();
}

void MainWindow::CmdCopyBlockToRight() {
    m_splitView.CopyCurrentDiffBlock(true);
}

void MainWindow::CmdCopyBlockToLeft() {
    m_splitView.CopyCurrentDiffBlock(false);
}

void MainWindow::ApplyLanguage() {
    UiSetLanguage(m_settings.language);

    // 툴바 툴팁
    for (const auto& tip : m_tips) {
        TOOLINFOW ti = {};
        ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_IDISHWND;
        ti.hwnd = m_hwnd;
        ti.uId = reinterpret_cast<UINT_PTR>(tip.first);
        ti.lpszText = const_cast<LPWSTR>(Tr(tip.second));
        SendMessageW(m_tooltip, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&ti));
    }

    // 리스트 패널(제목/파일 비교 버튼), 찾기 창
    UpdateListTitle();
    if (m_btnRefreshList) SetWindowTextW(m_btnRefreshList, Tr(L"파일 비교"));
    m_findDlg.RefreshTexts();

    UpdateWindowTitle();
    RedrawWindow(m_hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void MainWindow::CmdOpenSettings() {
    SettingsDialog dlg;
    const UiLang oldLang = m_settings.language;
    if (dlg.ShowModal(m_hwnd, m_hInst, m_settings)) {
        m_settings.Save(GetSettingsFilePath());
        if (m_settings.language != oldLang) ApplyLanguage();
        ApplyTheme();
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

        // 열린 탭들의 diff 재계산 및 리스트 갱신
        for (auto& tab : m_tabs) {
            tab->diff = ComputeSideBySideDiff(
                tab->leftLines, tab->rightLines,
                tab->rightExists, tab->leftExists,
                m_settings.ignoreCase, m_settings.ignoreWhitespace);
        }
        m_splitView.RefreshScrollbars();
        InvalidateRect(m_splitView.GetHwnd(), nullptr, FALSE);
        SyncMinimapState();
        UpdateCopyBlockButtonsState();
        if (!m_allScannedFiles.empty() ||
            (GetWindowTextLengthW(m_editLeftPath) > 0 && GetWindowTextLengthW(m_editRightPath) > 0)) {
            RefreshFileList();
        }
    }
}

void MainWindow::ShowMainMenu() {
    HMENU hMenu = CreatePopupMenu();
    bool canSave = (m_activeTab >= 0 && m_activeTab < (int)m_tabs.size() && m_tabs[m_activeTab]->IsDirty());
    bool anyDirty = false;
    for (const auto& t : m_tabs) if (t->IsDirty()) { anyDirty = true; break; }

    AppendMenuW(hMenu, MF_STRING, IDM_MENU_NEWWORK,  Tr(L"새 작업\tCtrl+N"));
    AppendMenuW(hMenu, MF_STRING | (canSave ? MF_ENABLED : MF_GRAYED), IDM_MENU_SAVE, Tr(L"저장\tCtrl+S"));
    AppendMenuW(hMenu, MF_STRING | (anyDirty ? MF_ENABLED : MF_GRAYED), IDM_MENU_SAVEALL, Tr(L"모두 저장\tCtrl+Shift+S"));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_MENU_FIND,     Tr(L"찾기\tCtrl+F"));
    AppendMenuW(hMenu, MF_STRING | (m_listPanel.IsVisible() ? MF_CHECKED : MF_UNCHECKED), IDM_MENU_LIST, Tr(L"리스트 패널 보기\tAlt+1"));
    AppendMenuW(hMenu, MF_STRING | (m_minimap.IsVisible() ? MF_CHECKED : MF_UNCHECKED), IDM_MENU_MINIMAP, Tr(L"미니맵 보기\tF3"));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_MENU_SETTINGS, Tr(L"설정\tCtrl+,"));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, IDM_MENU_EXIT,     Tr(L"종료"));

    RECT br = {};
    GetWindowRect(m_tbMenu, &br);
    int cmd = TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD,
        br.left, br.bottom + 2, 0, m_hwnd, nullptr);
    DestroyMenu(hMenu);

    switch (cmd) {
    case IDM_MENU_NEWWORK:  CmdNewWorkspace(); break;
    case IDM_MENU_SAVE:     CmdSaveActive(); break;
    case IDM_MENU_SAVEALL:  SaveAllDirtyTabs(); break;
    case IDM_MENU_FIND:     CmdFind(); break;
    case IDM_MENU_LIST:     CmdToggleListPanel(); break;
    case IDM_MENU_MINIMAP:  CmdToggleMinimap(); break;
    case IDM_MENU_SETTINGS: CmdOpenSettings(); break;
    case IDM_MENU_EXIT:     SendMessageW(m_hwnd, WM_CLOSE, 0, 0); break;
    }
}
