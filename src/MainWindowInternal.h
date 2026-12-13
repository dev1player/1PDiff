#pragma once
#include "MainWindow.h"
#include "ui/UiI18n.h"
#include "SettingsDialog.h"
#include "NewCompareDialog.h"
#include "ui/UiMessageBox.h"
#include <windowsx.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <algorithm>
#include <cstdio>

enum {
    IDC_TB_MENU = 1001,
    IDC_TB_NEWWORK = 1002,
    IDC_TB_SAVE = 1003,
    IDC_TB_FIND = 1004,
    IDC_TB_LIST = 1005,
    IDC_TB_MINIMAP = 1006,
    IDC_TB_SETTINGS = 1007,
    IDC_TB_PREVDIFF = 1008,
    IDC_TB_NEXTDIFF = 1009,
    IDC_TB_COPY_LEFT = 1010,
    IDC_TB_COPY_RIGHT = 1011,

    IDC_DOC_TABBAR = 1101,

    IDC_LP_EDIT_LEFT = 1201,
    IDC_LP_BTN_LEFT = 1202,
    IDC_LP_EDIT_RIGHT = 1203,
    IDC_LP_BTN_RIGHT = 1204,
    IDC_LP_BTN_REFRESH = 1205,
    IDC_LP_LISTBOX = 1206,

    IDM_MENU_NEWWORK = 2001,
    IDM_MENU_SAVE = 2002,
    IDM_MENU_SAVEALL = 2003,
    IDM_MENU_FIND = 2004,
    IDM_MENU_LIST = 2005,
    IDM_MENU_MINIMAP = 2006,
    IDM_MENU_SETTINGS = 2007,
    IDM_MENU_EXIT = 2008,

    IDM_LP_OPT_ONLYDIFF = 2201,
    IDM_LP_OPT_SHOWDELETED = 2202,
    IDM_LP_OPT_SHOWADDED = 2203,
    IDM_LP_OPT_FILENAMEONLY = 2204,
    IDM_LP_OPT_SUBFOLDERS = 2205,
    IDM_LP_OPT_IGNORECASE = 2206,
    IDM_LP_OPT_IGNOREWS = 2207
};

inline constexpr int kToolbarHeight = 40;
inline constexpr int kTabBarHeight = 32;

inline COLORREF BlendWinColor(COLORREF a, COLORREF b, int alphaA) {
    int inv = 255 - alphaA;
    return RGB(
        (GetRValue(a) * alphaA + GetRValue(b) * inv) / 255,
        (GetGValue(a) * alphaA + GetGValue(b) * inv) / 255,
        (GetBValue(a) * alphaA + GetBValue(b) * inv) / 255);
}

inline void DrawFolderGdiIcon(HDC hdc, const RECT& rc, COLORREF iconCol) {
    int cx = (rc.left + rc.right) / 2;
    int cy = (rc.top + rc.bottom) / 2;
    int penW = (std::max)(1, Sc(1));
    HPEN pen = CreatePen(PS_SOLID, penW, iconCol);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

    POINT pts[] = {
        { cx - Sc(6), cy - Sc(5) },
        { cx - Sc(1), cy - Sc(5) },
        { cx + Sc(1), cy - Sc(3) },
        { cx + Sc(6), cy - Sc(3) },
        { cx + Sc(6), cy + Sc(5) },
        { cx - Sc(6), cy + Sc(5) },
        { cx - Sc(6), cy - Sc(5) }
    };
    Polyline(hdc, pts, 7);
    MoveToEx(hdc, cx - Sc(6), cy - Sc(2), nullptr);
    LineTo(hdc, cx + Sc(6), cy - Sc(2));

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

bool BrowseFileOrFolderDialog(HWND hOwner, std::wstring& outPath);
