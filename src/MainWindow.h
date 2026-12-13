#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <vector>
#include <memory>
#include <string>
#include "Theme.h"
#include "Settings.h"
#include "DiffEngine.h"
#include "CustomTabBar.h"
#include "DockPanel.h"
#include "FindDialog.h"
#include "FlatControls.h"
#include "DiffSplitView.h"
#include "DiffMinimap.h"

class MainWindow {
public:
    bool Create(HINSTANCE hInst, int nCmdShow);
    HWND GetHwnd() const { return m_hwnd; }
    HWND GetFindDialogHwnd() const { return m_findDlg.GetHwnd(); }
    bool HandleShortcutMessage(const MSG& msg);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK ListContainerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK DropPathEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK FileListSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    void CreateToolbar();
    void CreateWorkspace();
    void LayoutAll();
    void LayoutListContainer();
    void ApplyTheme();
    void DrawToolbarIcon(const DRAWITEMSTRUCT* dis);
    void UpdateSaveButtonState();
    void UpdateCopyBlockButtonsState();
    void UpdateWindowTitle();
    void SyncMinimapState();

    // List panel actions
    void BrowsePathIntoEdit(HWND hEdit, HWND hAnchorBtn);
    void ShowListPanelOptionsMenu(const RECT& btnScreenRect);
    void RefreshFileList();
    void SyncListScrollbar();
    void OpenFileItemInTab(int visibleIdx);

    // Tab & document actions
    void OpenEmptyCompareTab();
    void RefreshDocTabBar();
    void SwitchToTab(int idx);
    bool ConfirmCloseTab(int idx);
    void CmdCloseTab(int idx);
    bool CmdCloseAllTabs();
    bool SaveTabAt(int idx);
    bool SaveAllDirtyTabs();

    // Toolbar / shortcut commands
    void ShowMainMenu();
    void CmdNewWorkspace();
    void CmdSaveActive();
    void CmdFind();
    void CmdToggleListPanel();
    void CmdToggleMinimap();
    void CmdCopyBlockToRight();
    void CmdCopyBlockToLeft();
    void CmdOpenSettings();
    void ApplyLanguage();       // 언어 변경 후 이미 만들어진 창의 텍스트를 다시 설정
    void UpdateListTitle();
    void ExecuteAction(ActionId action);

    // Dock preview helper
    bool ComputeDockDrop(POINT screenPt, DockPanel* self, DockSide& outSide, RECT& outPreviewRect) const;
    void ShowDockPreview(const RECT& screenRect);
    void HideDockPreview();

    HINSTANCE m_hInst = nullptr;
    HWND m_hwnd = nullptr;
    HFONT m_uiFont = nullptr;
    HFONT m_uiBoldFont = nullptr;
    HBRUSH m_toolbarBrush = nullptr;
    HBRUSH m_panelBrush = nullptr;
    HBRUSH m_editBrush = nullptr;
    HWND m_tooltip = nullptr;
    std::vector<std::pair<HWND, const wchar_t*>> m_tips;   // (툴바 컨트롤, 한국어 원문 툴팁)
    int m_listDiffCount = 0;

    // Toolbar controls
    HWND m_tbMenu = nullptr;
    HWND m_tbNewWork = nullptr;
    HWND m_tbSave = nullptr;
    HWND m_tbFind = nullptr;
    HWND m_tbList = nullptr;
    HWND m_tbMinimap = nullptr;
    HWND m_tbSettings = nullptr;
    HWND m_tbPrevDiff = nullptr;
    HWND m_tbNextDiff = nullptr;
    HWND m_tbCopyToLeft = nullptr;
    HWND m_tbCopyToRight = nullptr;

    // Dockable List Panel
    DockPanel m_listPanel;
    HWND m_listContainer = nullptr;
    HWND m_lblLeftPath = nullptr;
    HWND m_editLeftPath = nullptr;
    HWND m_btnPickLeft = nullptr;
    HWND m_lblRightPath = nullptr;
    HWND m_editRightPath = nullptr;
    HWND m_btnPickRight = nullptr;
    HWND m_btnRefreshList = nullptr;
    HWND m_fileListBox = nullptr;
    FlatScrollbar m_listScroll;

    // Minimap, Document Tabs & Split Diff View
    DiffMinimap m_minimap;
    CustomTabBar m_docTabBar;
    DiffSplitView m_splitView;
    FindDialog m_findDlg;

    // Dock drop preview overlay
    HWND m_dockPreviewWnd = nullptr;

    // State
    AppSettings m_settings;
    std::vector<DiffFileItem> m_allScannedFiles;
    std::vector<int> m_visibleFileIndices;
    std::vector<std::unique_ptr<DiffDocumentTab>> m_tabs;
    int m_activeTab = -1;
};
