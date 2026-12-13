#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <functional>
#include "Theme.h"
#include "DiffSplitView.h"

class DiffMinimap {
public:
    bool Create(HWND hParent, HINSTANCE hInst);
    HWND GetHwnd() const { return m_hwnd; }

    void SetDocument(DiffDocumentTab* doc);
    void SetViewport(int firstRow, int visibleRows);
    void SetTheme(AppTheme theme);
    void SetDiffColors(COLORREF added, COLORREF deleted, COLORREF modified);
    void SetVisible(bool visible);
    bool IsVisible() const { return m_visible; }
    void Invalidate();

    std::function<void(int targetRow)> onJumpToRow;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);
    void Paint(HDC hdc);
    void JumpFromMouseY(int y);

    HWND m_hwnd = nullptr;
    DiffDocumentTab* m_doc = nullptr;
    AppTheme m_theme = AppTheme::Light;
    COLORREF m_colAdded = RGB(219, 234, 254);
    COLORREF m_colDeleted = RGB(254, 226, 226);
    COLORREF m_colModified = RGB(220, 252, 231);
    int m_firstRow = 0;
    int m_visibleRows = 1;
    bool m_visible = true;
    bool m_dragging = false;
};
