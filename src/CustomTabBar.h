#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include "Theme.h"

struct TabItemInfo {
    std::wstring title;
    bool modified = false;
};

class CustomTabBar {
public:
    bool Create(HWND hParent, HINSTANCE hInst, int id, bool showAddButton, int maxTabWidth = 200);
    HWND GetHwnd() const { return m_hwnd; }

    void SetTabs(const std::vector<TabItemInfo>& tabs, int activeIndex);
    void SetActiveIndex(int index);
    void SetTheme(AppTheme theme);

    std::function<void(int)> onSelectTab;
    std::function<void(int)> onCloseTab;
    std::function<void()> onAddTab;
    std::function<void(int, const std::wstring&)> onRenameTab;
    std::function<void(int, POINT screenPt)> onDetachTab;
    std::function<void(int fromIndex, int toIndex)> onReorderTab;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK RenameEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    void RecalcLayout();
    void OnPaint(HDC hdc);
    void BeginRename(int index);
    void EndRename(bool commit);
    void UpdateTooltipForTab(int index);
    bool IsTabTitleTruncated(int index) const;
    int HitTestTab(POINT pt) const;
    int HitTestClose(POINT pt) const;
    bool HitTestAdd(POINT pt) const;
    bool HitTestDropdown(POINT pt) const;

    HWND m_hwnd = nullptr;
    HINSTANCE m_hInst = nullptr;
    HWND m_tooltip = nullptr;
    HWND m_renameEdit = nullptr;
    WNDPROC m_origEditProc = nullptr;
    HBRUSH m_editBrush = nullptr;
    int m_renameIndex = -1;
    HFONT m_font = nullptr;
    AppTheme m_theme = AppTheme::Light;
    bool m_showAddButton = false;
    int m_maxTabWidth = 200;

    std::vector<TabItemInfo> m_tabs;
    std::vector<RECT> m_tabRects;
    std::vector<RECT> m_closeRects;
    RECT m_addRect = {};
    RECT m_dropdownRect = {};
    bool m_overflow = false;
    bool m_hoverDropdown = false;

    int m_activeIndex = 0;
    int m_hoverTab = -1;
    int m_hoverClose = -1;
    bool m_hoverAdd = false;
    bool m_trackingMouse = false;
    int m_dragTab = -1;
    POINT m_dragStartPt = {};
};
