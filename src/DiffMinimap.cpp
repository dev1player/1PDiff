#include "DiffMinimap.h"
#include <windowsx.h>
#include <algorithm>

namespace {
const wchar_t* kDiffMinimapClass = L"1PDiffMinimap";
constexpr int kTopCapHeight = 32; // matches kTabBarHeight

COLORREF BlendMinimapColor(COLORREF a, COLORREF b, int alphaA) {
    int inv = 255 - alphaA;
    return RGB(
        (GetRValue(a) * alphaA + GetRValue(b) * inv) / 255,
        (GetGValue(a) * alphaA + GetGValue(b) * inv) / 255,
        (GetBValue(a) * alphaA + GetBValue(b) * inv) / 255);
}
} // namespace

bool DiffMinimap::Create(HWND hParent, HINSTANCE hInst) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    wc.lpszClassName = kDiffMinimapClass;
    wc.style = CS_HREDRAW | CS_VREDRAW;
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(0, kDiffMinimapClass, L"",
        WS_CHILD | (m_visible ? WS_VISIBLE : 0) | WS_CLIPSIBLINGS,
        0, 0, Sc(40), 400, hParent, nullptr, hInst, this);
    return m_hwnd != nullptr;
}

void DiffMinimap::SetDocument(DiffDocumentTab* doc) {
    m_doc = doc;
    Invalidate();
}

void DiffMinimap::SetViewport(int firstRow, int visibleRows) {
    m_firstRow = firstRow;
    m_visibleRows = (std::max)(1, visibleRows);
    Invalidate();
}

void DiffMinimap::SetTheme(AppTheme theme) {
    m_theme = theme;
    Invalidate();
}

void DiffMinimap::SetDiffColors(COLORREF added, COLORREF deleted, COLORREF modified) {
    m_colAdded = added;
    m_colDeleted = deleted;
    m_colModified = modified;
    Invalidate();
}

void DiffMinimap::SetVisible(bool visible) {
    m_visible = visible;
    if (m_hwnd) {
        ShowWindow(m_hwnd, visible ? SW_SHOW : SW_HIDE);
        if (visible) Invalidate();
    }
}

void DiffMinimap::Invalidate() {
    if (m_hwnd && m_visible) {
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void DiffMinimap::JumpFromMouseY(int y) {
    if (!m_doc || m_doc->diff.rows.empty() || !onJumpToRow) return;
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    int mapTop = Sc(kTopCapHeight);
    int mapH = (std::max)(1, (int)(rc.bottom - mapTop));
    int relY = (std::max)(0, (std::min)(mapH - 1, y - mapTop));
    int totalRows = (int)m_doc->diff.rows.size();
    int targetRow = MulDiv(relY, totalRows, mapH);
    targetRow = (std::max)(0, (std::min)(totalRows - 1, targetRow));
    onJumpToRow(targetRow);
}

void DiffMinimap::Paint(HDC hdc) {
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    ThemeColors c = GetThemeColors(m_theme);
    int capH = (std::min)(h, Sc(kTopCapHeight));

    // Top cap matching tab bar height
    RECT capRc = { 0, 0, w, capH };
    HBRUSH capBr = CreateSolidBrush(c.bgTabBar);
    FillRect(memDC, &capRc, capBr);
    DeleteObject(capBr);

    // Map body background
    RECT mapRc = { 0, capH, w, h };
    HBRUSH bgBr = CreateSolidBrush(c.bgPanel);
    FillRect(memDC, &mapRc, bgBr);
    DeleteObject(bgBr);

    HPEN borderPen = CreatePen(PS_SOLID, 1, c.border);
    HPEN oldPen = (HPEN)SelectObject(memDC, borderPen);
    MoveToEx(memDC, 0, capH - 1, nullptr);
    LineTo(memDC, w, capH - 1);
    MoveToEx(memDC, w - 1, 0, nullptr);
    LineTo(memDC, w - 1, h);
    SelectObject(memDC, oldPen);
    DeleteObject(borderPen);

    int mapTop = capH + Sc(2);
    int mapBot = h - Sc(2);
    int mapH = mapBot - mapTop;

    if (m_doc && !m_doc->diff.rows.empty() && mapH > 4 && w > Sc(8)) {
        int totalRows = (int)m_doc->diff.rows.size();
        int barLeft = Sc(3);
        int barRight = w - Sc(4);
        int midX = (barLeft + barRight) / 2;
        int minMarkH = (std::max)(2, Sc(2));

        HBRUSH brAdded = CreateSolidBrush(m_colAdded);
        HBRUSH brDeleted = CreateSolidBrush(m_colDeleted);
        HBRUSH brModified = CreateSolidBrush(m_colModified);

        for (int r = 0; r < totalRows; ++r) {
            DiffRowKind kind = m_doc->diff.rows[r].kind;
            if (kind == DiffRowKind::Equal || kind == DiffRowKind::EmptyPad) continue;

            int y0 = mapTop + MulDiv(r, mapH, totalRows);
            int y1 = mapTop + MulDiv(r + 1, mapH, totalRows);
            if (y1 - y0 < minMarkH) y1 = y0 + minMarkH;
            if (y1 > mapBot) y1 = mapBot;
            if (y0 >= y1) continue;

            if (kind == DiffRowKind::Deleted) {
                RECT mark = { barLeft, y0, midX, y1 };
                FillRect(memDC, &mark, brDeleted);
            } else if (kind == DiffRowKind::Added) {
                RECT mark = { midX, y0, barRight, y1 };
                FillRect(memDC, &mark, brAdded);
            } else if (kind == DiffRowKind::Modified) {
                RECT mark = { barLeft, y0, barRight, y1 };
                FillRect(memDC, &mark, brModified);
            }
        }

        DeleteObject(brAdded);
        DeleteObject(brDeleted);
        DeleteObject(brModified);

        // Current caret marker line
        int caretR = (std::max)(0, (std::min)(totalRows - 1, m_doc->caretRow));
        int caretY = mapTop + MulDiv(caretR, mapH, totalRows);
        HPEN caretPen = CreatePen(PS_SOLID, (std::max)(1, Sc(2)), c.accent);
        HPEN oldCP = (HPEN)SelectObject(memDC, caretPen);
        MoveToEx(memDC, Sc(2), caretY, nullptr);
        LineTo(memDC, w - Sc(3), caretY);
        SelectObject(memDC, oldCP);
        DeleteObject(caretPen);

        // Visible viewport box
        int visStart = (std::max)(0, (std::min)(totalRows - 1, m_firstRow));
        int visEnd = (std::max)(visStart + 1, (std::min)(totalRows, visStart + m_visibleRows));
        int vy0 = mapTop + MulDiv(visStart, mapH, totalRows);
        int vy1 = mapTop + MulDiv(visEnd, mapH, totalRows);
        if (vy1 - vy0 < Sc(8)) vy1 = (std::min)(mapBot, vy0 + Sc(8));

        COLORREF vpBorderCol = BlendMinimapColor(c.accent, c.border, 170);
        HPEN vpPen = CreatePen(PS_SOLID, 1, vpBorderCol);
        HPEN oldVP = (HPEN)SelectObject(memDC, vpPen);
        HBRUSH oldVB = (HBRUSH)SelectObject(memDC, GetStockObject(NULL_BRUSH));
        Rectangle(memDC, Sc(1), vy0, w - Sc(2), vy1);
        SelectObject(memDC, oldVB);
        SelectObject(memDC, oldVP);
        DeleteObject(vpPen);
    }

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

LRESULT CALLBACK DiffMinimap::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    DiffMinimap* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<DiffMinimap*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<DiffMinimap*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT DiffMinimap::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(m_hwnd, &ps);
        Paint(hdc);
        EndPaint(m_hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        m_dragging = true;
        SetCapture(m_hwnd);
        JumpFromMouseY(GET_Y_LPARAM(lp));
        return 0;
    case WM_MOUSEMOVE:
        if (m_dragging) {
            JumpFromMouseY(GET_Y_LPARAM(lp));
            return 0;
        }
        break;
    case WM_LBUTTONUP:
        if (m_dragging) {
            m_dragging = false;
            ReleaseCapture();
            return 0;
        }
        break;
    }
    return DefWindowProcW(m_hwnd, msg, wp, lp);
}
