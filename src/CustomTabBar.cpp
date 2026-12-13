#include "CustomTabBar.h"
#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>

static const wchar_t* kTabBarClass = L"1PDiffCustomTabBar";

bool CustomTabBar::Create(HWND hParent, HINSTANCE hInst, int id, bool showAddButton, int maxTabWidth) {
    m_hInst = hInst;
    m_showAddButton = showAddButton;
    m_maxTabWidth = maxTabWidth;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kTabBarClass;
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    RegisterClassExW(&wc);

    m_font = CreateFontW(-Sc(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"맑은 고딕");

    m_hwnd = CreateWindowExW(0, kTabBarClass, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        0, 0, 100, 32, hParent, reinterpret_cast<HMENU>((INT_PTR)id), hInst, this);

    if (m_hwnd) {
        m_tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
            WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
            CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
            m_hwnd, nullptr, hInst, nullptr);
        if (m_tooltip) {
            SendMessageW(m_tooltip, TTM_SETDELAYTIME, TTDT_INITIAL, 2000);
            TOOLINFOW ti = {};
            ti.cbSize = sizeof(ti);
            ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
            ti.hwnd = m_hwnd;
            ti.uId = reinterpret_cast<UINT_PTR>(m_hwnd);
            ti.lpszText = const_cast<LPWSTR>(L"");
            SendMessageW(m_tooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
            SendMessageW(m_tooltip, TTM_ACTIVATE, FALSE, 0);
        }
    }

    return m_hwnd != nullptr;
}

void CustomTabBar::SetTabs(const std::vector<TabItemInfo>& tabs, int activeIndex) {
    m_tabs = tabs;
    m_activeIndex = activeIndex;
    RecalcLayout();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void CustomTabBar::SetActiveIndex(int index) {
    m_activeIndex = index;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void CustomTabBar::SetTheme(AppTheme theme) {
    m_theme = theme;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void CustomTabBar::RecalcLayout() {
    m_tabRects.clear();
    m_closeRects.clear();
    SetRectEmpty(&m_addRect);
    SetRectEmpty(&m_dropdownRect);
    m_overflow = false;

    if (!m_hwnd) return;
    RECT rcClient = {};
    GetClientRect(m_hwnd, &rcClient);
    int cw = rcClient.right - rcClient.left;
    int h = rcClient.bottom - rcClient.top;
    if (h <= 0) h = Sc(32);

    HDC hdc = GetDC(m_hwnd);
    HFONT oldFont = (HFONT)SelectObject(hdc, m_font);

    int x = Sc(4);
    const int minW = Sc(72);
    const int closeBtnSize = Sc(18);
    const int padLeft = Sc(10);
    const int padRight = Sc(8);

    for (size_t i = 0; i < m_tabs.size(); ++i) {
        SIZE sz = {};
        const auto& title = m_tabs[i].title;
        GetTextExtentPoint32W(hdc, title.c_str(), (int)title.size(), &sz);

        int w = padLeft + sz.cx + 10 + closeBtnSize + padRight;
        w = std::max(minW, std::min(m_maxTabWidth, w));

        RECT tr = { x, Sc(3), x + w, h };
        m_tabRects.push_back(tr);

        int cy = (tr.top + tr.bottom) / 2;
        RECT cr = {
            tr.right - padRight - closeBtnSize,
            cy - closeBtnSize / 2,
            tr.right - padRight,
            cy + closeBtnSize / 2
        };
        m_closeRects.push_back(cr);

        x += w + 2;
    }

    int addW = m_showAddButton ? Sc(28) : 0;
    if (cw > 0 && x + addW > cw) {
        m_overflow = true;
        int btnSize = Sc(24);
        int cy = h / 2;
        m_dropdownRect = { cw - btnSize - Sc(4), cy - btnSize / 2, cw - Sc(4), cy + btnSize / 2 };
    }

    if (m_showAddButton) {
        int btnSize = Sc(24);
        int cy = h / 2;
        int addX = m_overflow ? (m_dropdownRect.left - btnSize - Sc(4)) : (x + Sc(2));
        m_addRect = { addX, cy - btnSize / 2, addX + btnSize, cy + btnSize / 2 };
    }

    SelectObject(hdc, oldFont);
    ReleaseDC(m_hwnd, hdc);
}

int CustomTabBar::HitTestTab(POINT pt) const {
    for (size_t i = 0; i < m_tabRects.size(); ++i) {
        if (PtInRect(&m_tabRects[i], pt)) return (int)i;
    }
    return -1;
}

int CustomTabBar::HitTestClose(POINT pt) const {
    for (size_t i = 0; i < m_closeRects.size(); ++i) {
        if (PtInRect(&m_closeRects[i], pt)) return (int)i;
    }
    return -1;
}

bool CustomTabBar::HitTestAdd(POINT pt) const {
    return m_showAddButton && PtInRect(&m_addRect, pt);
}

bool CustomTabBar::HitTestDropdown(POINT pt) const {
    return m_overflow && PtInRect(&m_dropdownRect, pt);
}

void CustomTabBar::OnPaint(HDC hdc) {
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    // Double buffer
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, bmp);

    ThemeColors c = GetThemeColors(m_theme);

    HBRUSH bgBrush = CreateSolidBrush(c.bgTabBar);
    FillRect(memDC, &rc, bgBrush);
    DeleteObject(bgBrush);

    // Bottom separator line
    HPEN borderPen = CreatePen(PS_SOLID, 1, c.border);
    HPEN oldPen = (HPEN)SelectObject(memDC, borderPen);
    MoveToEx(memDC, 0, h - 1, nullptr);
    LineTo(memDC, w, h - 1);

    HFONT oldFont = (HFONT)SelectObject(memDC, m_font);
    SetBkMode(memDC, TRANSPARENT);

    int tabsClipRight = m_overflow ? (m_showAddButton ? m_addRect.left - 2 : m_dropdownRect.left - 2) : w;
    for (size_t i = 0; i < m_tabs.size(); ++i) {
        bool isActive = ((int)i == m_activeIndex);
        bool isHover = ((int)i == m_hoverTab);
        const RECT& tr = m_tabRects[i];
        const RECT& cr = m_closeRects[i];
        if (tr.left >= tabsClipRight) break;

        COLORREF tabBg = isActive ? c.bgTabActive : (isHover ? c.bgTabHover : c.bgTabInactive);
        HBRUSH tb = CreateSolidBrush(tabBg);
        FillRect(memDC, &tr, tb);
        DeleteObject(tb);

        // Border around active tab
        if (isActive) {
            MoveToEx(memDC, tr.left, tr.bottom - 1, nullptr);
            LineTo(memDC, tr.left, tr.top);
            LineTo(memDC, tr.right - 1, tr.top);
            LineTo(memDC, tr.right - 1, tr.bottom);

            // Top accent line
            HBRUSH acc = CreateSolidBrush(c.accent);
            RECT accR = { tr.left, tr.top, tr.right, tr.top + Sc(2) };
            FillRect(memDC, &accR, acc);
            DeleteObject(acc);
        }

        // Title text with ellipsis
        RECT textRc = { tr.left + Sc(10), tr.top, cr.left - Sc(4), tr.bottom };
        SetTextColor(memDC, isActive ? c.textPrimary : c.textSecondary);
        DrawTextW(memDC, m_tabs[i].title.c_str(), -1, &textRc,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        // Rightmost button:
        // - Default: 'x'
        // - Modified: filled circle dot, switching to 'x' when hovered (Windows Notepad style)
        bool closeHover = ((int)i == m_hoverClose);
        if (closeHover) {
            HBRUSH hb = CreateSolidBrush(c.closeHoverBg);
            FillRect(memDC, &cr, hb);
            DeleteObject(hb);
        }

        bool showDot = m_tabs[i].modified && !closeHover;
        int cx = (cr.left + cr.right) / 2;
        int cy = (cr.top + cr.bottom) / 2;

        if (showDot) {
            HBRUSH dotBrush = CreateSolidBrush(c.dirtyDot);
            HPEN dotPen = CreatePen(PS_SOLID, 1, c.dirtyDot);
            HBRUSH oldB = (HBRUSH)SelectObject(memDC, dotBrush);
            HPEN oldP2 = (HPEN)SelectObject(memDC, dotPen);
            Ellipse(memDC, cx - 3, cy - 3, cx + 4, cy + 4);
            SelectObject(memDC, oldB);
            SelectObject(memDC, oldP2);
            DeleteObject(dotBrush);
            DeleteObject(dotPen);
        } else {
            HPEN xPen = CreatePen(PS_SOLID, 1, isActive || closeHover ? c.textPrimary : c.textSecondary);
            HPEN oldP2 = (HPEN)SelectObject(memDC, xPen);
            int d = 4;
            MoveToEx(memDC, cx - d, cy - d, nullptr);
            LineTo(memDC, cx + d + 1, cy + d + 1);
            MoveToEx(memDC, cx + d, cy - d, nullptr);
            LineTo(memDC, cx - d - 1, cy + d + 1);
            SelectObject(memDC, oldP2);
            DeleteObject(xPen);
        }
    }

    // Optional '+' button right of tabs (or before dropdown when overflowing)
    if (m_showAddButton) {
        HBRUSH addBg = CreateSolidBrush(m_hoverAdd ? c.bgTabHover : c.bgTabBar);
        FillRect(memDC, &m_addRect, addBg);
        DeleteObject(addBg);
        int cx = (m_addRect.left + m_addRect.right) / 2;
        int cy = (m_addRect.top + m_addRect.bottom) / 2;
        HPEN pPen = CreatePen(PS_SOLID, 1, c.textPrimary);
        HPEN oldP2 = (HPEN)SelectObject(memDC, pPen);
        MoveToEx(memDC, cx - 5, cy, nullptr);
        LineTo(memDC, cx + 6, cy);
        MoveToEx(memDC, cx, cy - 5, nullptr);
        LineTo(memDC, cx, cy + 6);
        SelectObject(memDC, oldP2);
        DeleteObject(pPen);
    }

    // Overflow dropdown (▼) button at the far right
    if (m_overflow) {
        HBRUSH ddBg = CreateSolidBrush(m_hoverDropdown ? c.bgTabHover : c.bgTabBar);
        FillRect(memDC, &m_dropdownRect, ddBg);
        DeleteObject(ddBg);
        int cx = (m_dropdownRect.left + m_dropdownRect.right) / 2;
        int cy = (m_dropdownRect.top + m_dropdownRect.bottom) / 2;
        HBRUSH triBr = CreateSolidBrush(c.textPrimary);
        HPEN triPen = CreatePen(PS_SOLID, 1, c.textPrimary);
        HBRUSH oldB2 = (HBRUSH)SelectObject(memDC, triBr);
        HPEN oldP2 = (HPEN)SelectObject(memDC, triPen);
        POINT tri[] = { { cx - 4, cy - 2 }, { cx + 4, cy - 2 }, { cx, cy + 3 } };
        Polygon(memDC, tri, 3);
        SelectObject(memDC, oldB2);
        SelectObject(memDC, oldP2);
        DeleteObject(triBr);
        DeleteObject(triPen);
    }

    SelectObject(memDC, oldFont);
    SelectObject(memDC, oldPen);
    DeleteObject(borderPen);

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(bmp);
    DeleteDC(memDC);
}

LRESULT CALLBACK CustomTabBar::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    CustomTabBar* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<CustomTabBar*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<CustomTabBar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CustomTabBar::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        RecalcLayout();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(m_hwnd, &ps);
        OnPaint(hdc);
        EndPaint(m_hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!m_trackingMouse) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, m_hwnd, 0 };
            TrackMouseEvent(&tme);
            m_trackingMouse = true;
        }
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (m_dragTab >= 0 && (GetKeyState(VK_LBUTTON) & 0x8000)) {
            if (onDetachTab && std::abs(pt.y - m_dragStartPt.y) > 22) {
                int dragIdx = m_dragTab;
                m_dragTab = -1;
                if (GetCapture() == m_hwnd) ReleaseCapture();
                POINT spt = pt;
                ClientToScreen(m_hwnd, &spt);
                onDetachTab(dragIdx, spt);
                return 0;
            }
            if (onReorderTab && std::abs(pt.x - m_dragStartPt.x) > 8) {
                int targetIdx = -1;
                for (size_t i = 0; i < m_tabRects.size(); ++i) {
                    if (pt.x >= m_tabRects[i].left && pt.x <= m_tabRects[i].right) {
                        int mid = (m_tabRects[i].left + m_tabRects[i].right) / 2;
                        if (((int)i < m_dragTab && pt.x < mid) || ((int)i > m_dragTab && pt.x > mid)) {
                            targetIdx = (int)i;
                        }
                        break;
                    }
                }
                if (targetIdx >= 0 && targetIdx != m_dragTab) {
                    int from = m_dragTab;
                    m_dragTab = targetIdx;
                    m_dragStartPt.x = pt.x;
                    onReorderTab(from, targetIdx);
                    return 0;
                }
            }
        }
        int htTab = HitTestTab(pt);
        int htClose = HitTestClose(pt);
        bool htAdd = HitTestAdd(pt);
        bool htDrop = HitTestDropdown(pt);
        if (htDrop) { htTab = -1; htClose = -1; }
        if (htTab != m_hoverTab || htClose != m_hoverClose || htAdd != m_hoverAdd || htDrop != m_hoverDropdown) {
            int prevTab = m_hoverTab;
            m_hoverTab = htTab;
            m_hoverClose = htClose;
            m_hoverAdd = htAdd;
            m_hoverDropdown = htDrop;
            if (prevTab != m_hoverTab) {
                UpdateTooltipForTab(m_hoverTab);
            }
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        m_trackingMouse = false;
        m_hoverTab = -1;
        m_hoverClose = -1;
        m_hoverAdd = false;
        m_hoverDropdown = false;
        UpdateTooltipForTab(-1);
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDBLCLK: {
        if (onRenameTab) {
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            int htClose = HitTestClose(pt);
            int htTab = HitTestTab(pt);
            if (htTab >= 0 && htClose < 0) {
                BeginRename(htTab);
                return 0;
            }
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (HitTestDropdown(pt)) {
            HMENU hMenu = CreatePopupMenu();
            for (size_t i = 0; i < m_tabs.size(); ++i) {
                UINT flags = MF_STRING | (((int)i == m_activeIndex) ? MF_CHECKED : 0);
                AppendMenuW(hMenu, flags, 1000 + i, m_tabs[i].title.c_str());
            }
            RECT sr = m_dropdownRect;
            MapWindowPoints(m_hwnd, nullptr, reinterpret_cast<LPPOINT>(&sr), 2);
            int cmd = TrackPopupMenu(hMenu, TPM_RIGHTALIGN | TPM_TOPALIGN | TPM_RETURNCMD,
                sr.right, sr.bottom, 0, m_hwnd, nullptr);
            DestroyMenu(hMenu);
            if (cmd >= 1000 && cmd < 1000 + (int)m_tabs.size()) {
                if (onSelectTab) onSelectTab(cmd - 1000);
            }
            return 0;
        }
        if (HitTestAdd(pt)) {
            if (onAddTab) onAddTab();
            return 0;
        }
        int htClose = HitTestClose(pt);
        if (htClose >= 0) {
            if (onCloseTab) onCloseTab(htClose);
            return 0;
        }
        int htTab = HitTestTab(pt);
        if (htTab >= 0) {
            if (onSelectTab) onSelectTab(htTab);
            if (onDetachTab || onReorderTab) {
                m_dragTab = htTab;
                m_dragStartPt = pt;
                SetCapture(m_hwnd);
            }
            return 0;
        }
        return 0;
    }
    case WM_LBUTTONUP:
        if (m_dragTab >= 0) {
            m_dragTab = -1;
            if (GetCapture() == m_hwnd) ReleaseCapture();
        }
        return 0;
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        ThemeColors c = GetThemeColors(m_theme);
        if (m_editBrush) DeleteObject(m_editBrush);
        m_editBrush = CreateSolidBrush(c.bgControl);
        SetTextColor(hdc, c.textPrimary);
        SetBkColor(hdc, c.bgControl);
        return (LRESULT)m_editBrush;
    }
    case WM_DESTROY:
        if (m_renameEdit && IsWindow(m_renameEdit)) { DestroyWindow(m_renameEdit); m_renameEdit = nullptr; }
        if (m_tooltip && IsWindow(m_tooltip)) { DestroyWindow(m_tooltip); m_tooltip = nullptr; }
        if (m_editBrush) { DeleteObject(m_editBrush); m_editBrush = nullptr; }
        if (m_font) { DeleteObject(m_font); m_font = nullptr; }
        return 0;
    }
    return DefWindowProcW(m_hwnd, msg, wp, lp);
}

bool CustomTabBar::IsTabTitleTruncated(int index) const {
    if (index < 0 || index >= (int)m_tabs.size() || index >= (int)m_tabRects.size()) return false;
    int availW = (m_closeRects[index].left - Sc(4)) - (m_tabRects[index].left + Sc(10));
    if (availW <= 0) return false;
    HDC hdc = GetDC(m_hwnd);
    HFONT oldF = (HFONT)SelectObject(hdc, m_font);
    SIZE sz = {};
    GetTextExtentPoint32W(hdc, m_tabs[index].title.c_str(), (int)m_tabs[index].title.size(), &sz);
    SelectObject(hdc, oldF);
    ReleaseDC(m_hwnd, hdc);
    return sz.cx > availW;
}

void CustomTabBar::UpdateTooltipForTab(int index) {
    if (!m_tooltip) return;
    if (index >= 0 && index < (int)m_tabs.size() && IsTabTitleTruncated(index)) {
        TOOLINFOW ti = {};
        ti.cbSize = sizeof(ti);
        ti.hwnd = m_hwnd;
        ti.uId = reinterpret_cast<UINT_PTR>(m_hwnd);
        ti.lpszText = const_cast<LPWSTR>(m_tabs[index].title.c_str());
        SendMessageW(m_tooltip, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&ti));
        SendMessageW(m_tooltip, TTM_ACTIVATE, TRUE, 0);
    } else {
        SendMessageW(m_tooltip, TTM_ACTIVATE, FALSE, 0);
    }
}

LRESULT CALLBACK CustomTabBar::RenameEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    CustomTabBar* self = reinterpret_cast<CustomTabBar*>(GetPropW(hwnd, L"OPN_TABBAR"));
    if (self) {
        if (msg == WM_KEYDOWN) {
            if (wp == VK_RETURN) {
                self->EndRename(true);
                return 0;
            }
            if (wp == VK_ESCAPE) {
                self->EndRename(false);
                return 0;
            }
        } else if (msg == WM_KILLFOCUS) {
            self->EndRename(true);
            return 0;
        }
    }
    WNDPROC orig = self ? self->m_origEditProc : nullptr;
    return orig ? CallWindowProcW(orig, hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

void CustomTabBar::BeginRename(int index) {
    if (index < 0 || index >= (int)m_tabs.size() || index >= (int)m_tabRects.size()) return;
    EndRename(false);
    m_renameIndex = index;
    const RECT& tr = m_tabRects[index];
    int ex = tr.left + Sc(6);
    int ew = std::max(Sc(40), (int)(m_closeRects[index].left - ex - Sc(2)));
    int ey = tr.top + 3;
    int eh = std::max(18, (int)(tr.bottom - tr.top - 6));

    m_renameEdit = CreateWindowExW(0, L"EDIT", m_tabs[index].title.c_str(),
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        ex, ey, ew, eh, m_hwnd, nullptr, m_hInst, nullptr);
    SendMessageW(m_renameEdit, WM_SETFONT, (WPARAM)m_font, TRUE);
    SetPropW(m_renameEdit, L"OPN_TABBAR", this);
    m_origEditProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(m_renameEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(RenameEditProc)));
    SetFocus(m_renameEdit);
    SendMessageW(m_renameEdit, EM_SETSEL, 0, -1);
}

void CustomTabBar::EndRename(bool commit) {
    if (!m_renameEdit || !IsWindow(m_renameEdit)) {
        m_renameEdit = nullptr;
        m_renameIndex = -1;
        return;
    }
    HWND hEdit = m_renameEdit;
    int idx = m_renameIndex;
    m_renameEdit = nullptr;
    m_renameIndex = -1;

    std::wstring newTitle;
    if (commit && idx >= 0 && idx < (int)m_tabs.size()) {
        int len = GetWindowTextLengthW(hEdit);
        newTitle.resize(len);
        if (len > 0) GetWindowTextW(hEdit, &newTitle[0], len + 1);
    }
    if (m_origEditProc) {
        SetWindowLongPtrW(hEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(m_origEditProc));
        m_origEditProc = nullptr;
    }
    RemovePropW(hEdit, L"OPN_TABBAR");
    DestroyWindow(hEdit);

    if (commit && !newTitle.empty() && onRenameTab && idx >= 0 && idx < (int)m_tabs.size()) {
        onRenameTab(idx, newTitle);
    }
}
