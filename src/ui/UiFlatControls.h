#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include "UiTheme.h"

// ============================================================================
// FlatComboBox: Theme-aware, flat custom dropdown (replaces Win32 COMBOBOX)
// ============================================================================
class FlatComboBox {
public:
    std::function<void(int index, const std::wstring& text)> onSelectionChanged;

    bool Create(HWND hParent, HINSTANCE hInst, int id, int x, int y, int w, int h, HFONT font) {
        m_parent = hParent;
        m_hInst = hInst;
        m_id = id;
        m_font = font;

        RegisterClasses(hInst);

        m_hwnd = CreateWindowExW(0, L"1PFlatCombo", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            x, y, w, h, hParent, reinterpret_cast<HMENU>((INT_PTR)id), hInst, this);
        return m_hwnd != nullptr;
    }

    HWND GetHwnd() const { return m_hwnd; }

    void Clear() {
        m_items.clear();
        m_selected = -1;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    void AddItem(const std::wstring& text) {
        m_items.push_back(text);
    }

    void SetSelectedIndex(int idx) {
        if (idx >= -1 && idx < (int)m_items.size()) {
            m_selected = idx;
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        }
    }

    void SelectByText(const std::wstring& text) {
        for (size_t i = 0; i < m_items.size(); ++i) {
            if (_wcsicmp(m_items[i].c_str(), text.c_str()) == 0) {
                SetSelectedIndex((int)i);
                return;
            }
        }
    }

    int GetSelectedIndex() const { return m_selected; }
    std::wstring GetSelectedText() const {
        if (m_selected >= 0 && m_selected < (int)m_items.size()) return m_items[m_selected];
        return L"";
    }

    void SetTheme(AppTheme theme) {
        m_theme = theme;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        if (m_popup && IsWindow(m_popup)) InvalidateRect(m_popup, nullptr, FALSE);
    }

    void SetVisible(bool visible) {
        if (m_hwnd) ShowWindow(m_hwnd, visible ? SW_SHOW : SW_HIDE);
        if (!visible) ClosePopup();
    }

private:
    static void RegisterClasses(HINSTANCE hInst) {
        static bool registered = false;
        if (registered) return;
        registered = true;

        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ComboProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"1PFlatCombo";
        wc.style = CS_HREDRAW | CS_VREDRAW;
        RegisterClassExW(&wc);

        WNDCLASSEXW pwc = {};
        pwc.cbSize = sizeof(pwc);
        pwc.lpfnWndProc = PopupProc;
        pwc.hInstance = hInst;
        pwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        pwc.lpszClassName = L"1PFlatComboPopup";
        pwc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
        RegisterClassExW(&pwc);
    }

    void OpenPopup() {
        if (m_popup && IsWindow(m_popup)) {
            ClosePopup();
            return;
        }
        if (m_items.empty()) return;

        RECT rc = {};
        GetWindowRect(m_hwnd, &rc);
        int w = rc.right - rc.left;
        const int itemH = Sc(26);
        int maxVis = std::min<int>((int)m_items.size(), 9);
        int h = maxVis * itemH + 2;

        m_hoverItem = m_selected;
        m_scrollIdx = 0;
        if (m_selected >= maxVis) {
            m_scrollIdx = std::min<int>((int)m_items.size() - maxVis, m_selected - maxVis / 2);
        }

        m_popup = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            L"1PFlatComboPopup", L"",
            WS_POPUP | WS_VISIBLE,
            rc.left, rc.bottom + 1, w, h,
            m_hwnd, nullptr, m_hInst, this);
        if (m_popup) {
            SetCapture(m_popup);
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
    }

    void ClosePopup() {
        if (m_popup && IsWindow(m_popup)) {
            if (GetCapture() == m_popup) ReleaseCapture();
            DestroyWindow(m_popup);
        }
        m_popup = nullptr;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    static LRESULT CALLBACK ComboProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        FlatComboBox* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = reinterpret_cast<FlatComboBox*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->m_hwnd = hwnd;
        } else {
            self = reinterpret_cast<FlatComboBox*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEMOVE:
            if (!self->m_hover) {
                self->m_hover = true;
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSELEAVE:
            self->m_hover = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_LBUTTONDOWN:
            self->OpenPopup();
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc = {};
            GetClientRect(hwnd, &rc);
            ThemeColors c = GetThemeColors(self->m_theme);

            bool active = (self->m_popup && IsWindow(self->m_popup));
            COLORREF bg = self->m_hover || active ? c.bgTabHover : c.bgControl;
            HBRUSH br = CreateSolidBrush(bg);
            FillRect(hdc, &rc, br);
            DeleteObject(br);

            HPEN pen = CreatePen(PS_SOLID, 1, active ? c.accent : c.border);
            HPEN oldP = (HPEN)SelectObject(hdc, pen);
            HBRUSH oldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
            SelectObject(hdc, oldB);

            // Text
            HFONT oldF = (HFONT)SelectObject(hdc, self->m_font);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, c.textPrimary);
            RECT tr = { rc.left + 8, rc.top, rc.right - 22, rc.bottom };
            std::wstring txt = self->GetSelectedText();
            DrawTextW(hdc, txt.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            SelectObject(hdc, oldF);

            // Flat chevron arrow on right
            HPEN arrPen = CreatePen(PS_SOLID, 1, c.textSecondary);
            SelectObject(hdc, arrPen);
            int ax = rc.right - 13;
            int ay = (rc.top + rc.bottom) / 2 - 2;
            MoveToEx(hdc, ax - 4, ay, nullptr);
            LineTo(hdc, ax, ay + 4);
            LineTo(hdc, ax + 5, ay - 1);
            SelectObject(hdc, oldP);
            DeleteObject(arrPen);
            DeleteObject(pen);

            EndPaint(hwnd, &ps);
            return 0;
        }
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    static LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        FlatComboBox* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = reinterpret_cast<FlatComboBox*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        } else {
            self = reinterpret_cast<FlatComboBox*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

        const int itemH = Sc(26);
        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_CAPTURECHANGED:
            if (reinterpret_cast<HWND>(lp) != hwnd) {
                self->m_popup = nullptr;
                DestroyWindow(hwnd);
                if (self->m_hwnd) InvalidateRect(self->m_hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE: {
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            RECT rc = {};
            GetClientRect(hwnd, &rc);
            if (PtInRect(&rc, pt)) {
                int idx = self->m_scrollIdx + (pt.y - 1) / itemH;
                if (idx >= 0 && idx < (int)self->m_items.size() && idx != self->m_hoverItem) {
                    self->m_hoverItem = idx;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            int maxVis = std::min<int>((int)self->m_items.size(), 9);
            int maxScroll = std::max<int>(0, (int)self->m_items.size() - maxVis);
            self->m_scrollIdx = std::max<int>(0, std::min<int>(maxScroll, self->m_scrollIdx - (delta / 120)));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            RECT rc = {};
            GetClientRect(hwnd, &rc);
            if (!PtInRect(&rc, pt)) {
                self->ClosePopup();
                return 0;
            }
            int idx = self->m_scrollIdx + (pt.y - 1) / itemH;
            if (idx >= 0 && idx < (int)self->m_items.size()) {
                self->m_selected = idx;
                std::wstring chosen = self->m_items[idx];
                self->ClosePopup();
                if (self->onSelectionChanged) {
                    self->onSelectionChanged(idx, chosen);
                }
            } else {
                self->ClosePopup();
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc = {};
            GetClientRect(hwnd, &rc);
            ThemeColors c = GetThemeColors(self->m_theme);

            HBRUSH bg = CreateSolidBrush(c.bgControl);
            FillRect(hdc, &rc, bg);
            DeleteObject(bg);

            HFONT oldF = (HFONT)SelectObject(hdc, self->m_font);
            SetBkMode(hdc, TRANSPARENT);

            int maxVis = std::min<int>((int)self->m_items.size(), 9);
            for (int i = 0; i < maxVis; ++i) {
                int idx = self->m_scrollIdx + i;
                if (idx >= (int)self->m_items.size()) break;
                RECT ir = { 1, 1 + i * itemH, rc.right - 1, 1 + (i + 1) * itemH };
                if (idx == self->m_hoverItem) {
                    HBRUSH hb = CreateSolidBrush(c.bgTabHover);
                    FillRect(hdc, &ir, hb);
                    DeleteObject(hb);
                } else if (idx == self->m_selected) {
                    HBRUSH sb = CreateSolidBrush(c.bgTabActive);
                    FillRect(hdc, &ir, sb);
                    DeleteObject(sb);
                }
                if (idx == self->m_selected) {
                    HBRUSH acc = CreateSolidBrush(c.accent);
                    RECT accR = { ir.left, ir.top + 4, ir.left + 3, ir.bottom - 4 };
                    FillRect(hdc, &accR, acc);
                    DeleteObject(acc);
                }
                SetTextColor(hdc, c.textPrimary);
                RECT tr = { ir.left + 8, ir.top, ir.right - 8, ir.bottom };
                DrawTextW(hdc, self->m_items[idx].c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            HPEN pen = CreatePen(PS_SOLID, 1, c.border);
            HPEN oldP = (HPEN)SelectObject(hdc, pen);
            HBRUSH oldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
            SelectObject(hdc, oldB);
            SelectObject(hdc, oldP);
            DeleteObject(pen);
            SelectObject(hdc, oldF);

            EndPaint(hwnd, &ps);
            return 0;
        }
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    HWND m_hwnd = nullptr;
    HWND m_parent = nullptr;
    HWND m_popup = nullptr;
    HINSTANCE m_hInst = nullptr;
    HFONT m_font = nullptr;
    int m_id = 0;
    AppTheme m_theme = AppTheme::System;
    std::vector<std::wstring> m_items;
    int m_selected = -1;
    int m_hoverItem = -1;
    int m_scrollIdx = 0;
    bool m_hover = false;
};

// ============================================================================
// FlatScrollbar: Windows 11 Notepad-style thin (3px idle -> 10px hover) bar
// ============================================================================
class FlatScrollbar {
public:
    std::function<void(int newPos)> onScrollTo;

    bool Create(HWND hParent, HINSTANCE hInst, COLORREF trackBg = 0, bool useCustomBg = false, bool horizontal = false) {
        m_hInst = hInst;
        m_useCustomBg = useCustomBg;
        m_customBg = trackBg;
        m_horizontal = horizontal;

        static bool registered = false;
        if (!registered) {
            registered = true;
            WNDCLASSEXW wc = {};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = WndProc;
            wc.hInstance = hInst;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.lpszClassName = L"1PFlatScrollbar";
            wc.style = CS_HREDRAW | CS_VREDRAW;
            RegisterClassExW(&wc);
        }

        m_hwnd = CreateWindowExW(0, L"1PFlatScrollbar", L"",
            WS_CHILD | WS_CLIPSIBLINGS,
            0, 0, Sc(12), 100, hParent, nullptr, hInst, this);
        return m_hwnd != nullptr;
    }

    HWND GetHwnd() const { return m_hwnd; }
    bool IsVisible() const { return m_total > m_page; }

    void SetTheme(AppTheme theme, bool isEditorBg = true) {
        m_theme = theme;
        m_isEditorBg = isEditorBg;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    bool SetScrollInfo(int total, int page, int pos) {
        bool wasVisible = (m_total > m_page);
        m_total = (std::max)(0, total);
        m_page = (std::max)(1, page);
        m_pos = (std::max)(0, (std::min)((std::max)(0, m_total - m_page), pos));
        bool needShow = (m_total > m_page);
        if (m_hwnd) {
            ShowWindow(m_hwnd, needShow ? SW_SHOW : SW_HIDE);
            if (needShow) InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return wasVisible != needShow;
    }

    bool SetRange(int minPos, int maxPos, int page, int pos) {
        int total = (std::max)(0, maxPos - minPos);
        return SetScrollInfo(total, page, pos - minPos);
    }

private:
    RECT GetThumbRect(const RECT& rc) const {
        int h = rc.bottom - rc.top;
        int w = rc.right - rc.left;
        if (m_total <= m_page || h <= 0 || w <= 0) return { 0, 0, 0, 0 };

        int maxPos = (std::max)(1, m_total - m_page);
        if (!m_horizontal) {
            int thumbH = std::max<int>(24, (int)((double)m_page / m_total * h));
            thumbH = std::min<int>(h, thumbH);
            int maxTop = (std::max)(0, h - thumbH);
            int thumbTop = (int)((double)m_pos / maxPos * maxTop);
            int barW = (m_hover || m_dragging) ? 10 : 3;
            return { w - barW - 1, thumbTop, w - 1, thumbTop + thumbH };
        }

        int thumbW = std::max<int>(24, (int)((double)m_page / m_total * w));
        thumbW = std::min<int>(w, thumbW);
        int maxLeft = (std::max)(0, w - thumbW);
        int thumbLeft = (int)((double)m_pos / maxPos * maxLeft);
        int barH = (m_hover || m_dragging) ? 10 : 3;
        return { thumbLeft, h - barH - 1, thumbLeft + thumbW, h - 1 };
    }

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        FlatScrollbar* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = reinterpret_cast<FlatScrollbar*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->m_hwnd = hwnd;
        } else {
            self = reinterpret_cast<FlatScrollbar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEMOVE: {
            if (!self->m_hover) {
                self->m_hover = true;
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (self->m_dragging) {
                RECT rc = {};
                GetClientRect(hwnd, &rc);
                RECT tr = self->GetThumbRect(rc);
                int maxPos = (std::max)(0, self->m_total - self->m_page);
                int newPos = 0;
                if (self->m_horizontal) {
                    int w = rc.right - rc.left;
                    int thumbW = tr.right - tr.left;
                    int maxLeft = (std::max)(1, w - thumbW);
                    int x = GET_X_LPARAM(lp) - self->m_dragOffsetY;
                    x = (std::max)(0, (std::min)(maxLeft, x));
                    newPos = (int)((double)x / maxLeft * maxPos);
                } else {
                    int h = rc.bottom - rc.top;
                    int thumbH = tr.bottom - tr.top;
                    int maxTop = (std::max)(1, h - thumbH);
                    int y = GET_Y_LPARAM(lp) - self->m_dragOffsetY;
                    y = (std::max)(0, (std::min)(maxTop, y));
                    newPos = (int)((double)y / maxTop * maxPos);
                }
                if (newPos != self->m_pos) {
                    self->m_pos = newPos;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    if (self->onScrollTo) self->onScrollTo(newPos);
                }
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            self->m_hover = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_LBUTTONDOWN: {
            RECT rc = {};
            GetClientRect(hwnd, &rc);
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            RECT tr = self->GetThumbRect(rc);
            bool onThumb = self->m_horizontal
                ? (pt.x >= tr.left && pt.x <= tr.right)
                : (pt.y >= tr.top && pt.y <= tr.bottom);
            if (onThumb) {
                self->m_dragging = true;
                self->m_dragOffsetY = self->m_horizontal ? pt.x - tr.left : pt.y - tr.top;
                SetCapture(hwnd);
            } else {
                int maxPos = (std::max)(0, self->m_total - self->m_page);
                int newPos = 0;
                if (self->m_horizontal) {
                    int w = rc.right - rc.left;
                    int thumbW = tr.right - tr.left;
                    int maxLeft = (std::max)(1, w - thumbW);
                    int targetLeft = (std::max)(0, (std::min)(maxLeft, (int)pt.x - thumbW / 2));
                    newPos = (int)((double)targetLeft / maxLeft * maxPos);
                } else {
                    int h = rc.bottom - rc.top;
                    int thumbH = tr.bottom - tr.top;
                    int maxTop = (std::max)(1, h - thumbH);
                    int targetTop = (std::max)(0, (std::min)(maxTop, (int)pt.y - thumbH / 2));
                    newPos = (int)((double)targetTop / maxTop * maxPos);
                }
                self->m_pos = newPos;
                InvalidateRect(hwnd, nullptr, FALSE);
                if (self->onScrollTo) self->onScrollTo(newPos);
            }
            return 0;
        }
        case WM_LBUTTONUP:
            if (self->m_dragging) {
                self->m_dragging = false;
                ReleaseCapture();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc = {};
            GetClientRect(hwnd, &rc);
            ThemeColors c = GetThemeColors(self->m_theme);

            COLORREF trackCol = self->m_useCustomBg ? self->m_customBg : (self->m_isEditorBg ? c.bgEditor : c.bgPanel);
            if (self->m_hover || self->m_dragging) {
                trackCol = c.bgPanel;
            }
            HBRUSH bg = CreateSolidBrush(trackCol);
            FillRect(hdc, &rc, bg);
            DeleteObject(bg);

            RECT tr = self->GetThumbRect(rc);
            if ((self->m_horizontal ? tr.right > tr.left : tr.bottom > tr.top)) {
                COLORREF thumbCol = (self->m_hover || self->m_dragging) ? c.textSecondary : c.border;
                HBRUSH tb = CreateSolidBrush(thumbCol);
                HPEN tp = CreatePen(PS_SOLID, 1, thumbCol);
                HBRUSH oldB = (HBRUSH)SelectObject(hdc, tb);
                HPEN oldP = (HPEN)SelectObject(hdc, tp);
                int rad = (self->m_hover || self->m_dragging) ? 6 : 2;
                RoundRect(hdc, tr.left, tr.top, tr.right, tr.bottom, rad, rad);
                SelectObject(hdc, oldB);
                SelectObject(hdc, oldP);
                DeleteObject(tb);
                DeleteObject(tp);
            }

            EndPaint(hwnd, &ps);
            return 0;
        }
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    HWND m_hwnd = nullptr;
    HINSTANCE m_hInst = nullptr;
    AppTheme m_theme = AppTheme::System;
    bool m_isEditorBg = true;
    bool m_useCustomBg = false;
    COLORREF m_customBg = 0;
    int m_total = 0;
    int m_page = 1;
    int m_pos = 0;
    bool m_horizontal = false;
    bool m_hover = false;
    bool m_dragging = false;
    int m_dragOffsetY = 0;
};

