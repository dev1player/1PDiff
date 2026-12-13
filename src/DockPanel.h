#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <functional>
#include "Theme.h"

enum class DockSide {
    Left = 0,
    Right = 1,
    Floating = 2
};

enum class DockIconType {
    None = 0,
    List
};

class DockPanel {
public:
    bool Create(HWND hMainOwner, HINSTANCE hInst, const std::wstring& title, DockSide initialSide, int defaultWidth);
    HWND GetHwnd() const { return m_hwnd; }
    HWND GetContentHost() const { return m_hwnd; }

    void SetChildContent(HWND hChild);
    void SetVisible(bool visible);
    bool IsVisible() const { return m_visible; }

    DockSide GetDockSide() const { return m_side; }
    int GetWidth() const { return m_dockWidth; }
    void SetWidth(int w) { m_dockWidth = w; }
    void SetDockSide(DockSide side, const RECT* floatRect = nullptr);
    void SetTheme(AppTheme theme);
    void SetIconType(DockIconType iconType) { m_iconType = iconType; }
    void SetShowMoreButton(bool show);
    void SetTitleText(const std::wstring& title);

    void LayoutDocked(const RECT& rc);
    RECT GetContentRect() const;

    std::function<void()> onLayoutChanged;
    std::function<void()> onCloseRequested;
    std::function<void(RECT btnScreenRect)> onMoreClicked;
    std::function<DockSide(POINT screenPt, DockPanel* self)> onDropCheck;
    std::function<void(POINT screenPt, DockPanel* self)> onDragMove;
    std::function<void()> onDragEnd;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    void UpdateChildLayout();
    void PaintHeader(HDC hdc);

    HWND m_mainOwner = nullptr;
    HWND m_hwnd = nullptr;
    HWND m_child = nullptr;
    HFONT m_font = nullptr;
    std::wstring m_title;
    DockSide m_side = DockSide::Left;
    DockIconType m_iconType = DockIconType::None;
    AppTheme m_theme = AppTheme::Light;
    bool m_visible = true;
    bool m_showMoreBtn = false;
    int m_dockWidth = 310;
    const int m_headerHeight = Sc(28);

    RECT m_btnMore = {};
    RECT m_btnDockToggle = {};
    RECT m_btnClose = {};
    int m_titleRight = 0;
    int m_hoverBtn = 0; // 0 = none, 1 = more, 2 = dock, 3 = close
    bool m_trackingMouse = false;
    bool m_dragging = false;
    bool m_resizing = false;
    POINT m_dragStartScreen = {};
    POINT m_dragOffset = {};
    int m_resizeStartWidth = 0;
};
