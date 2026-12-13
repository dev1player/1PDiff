#include "DockPanel.h"
#include <windowsx.h>
#include <algorithm>

static const wchar_t* kDockPanelClass = L"1PDiffDockPanel";

bool DockPanel::Create(HWND hMainOwner, HINSTANCE hInst, const std::wstring& title, DockSide initialSide, int defaultWidth) {
    m_mainOwner = hMainOwner;
    m_title = title;
    m_side = initialSide;
    m_dockWidth = defaultWidth;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kDockPanelClass;
    wc.style = CS_HREDRAW | CS_VREDRAW;
    RegisterClassExW(&wc);

    m_font = CreateFontW(-Sc(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"맑은 고딕");

    DWORD style = (m_side == DockSide::Floating)
        ? (WS_POPUP | WS_THICKFRAME | WS_CLIPCHILDREN | (m_visible ? WS_VISIBLE : 0))
        : (WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | (m_visible ? WS_VISIBLE : 0));

    m_hwnd = CreateWindowExW(
        (m_side == DockSide::Floating) ? WS_EX_TOOLWINDOW : 0,
        kDockPanelClass, m_title.c_str(), style,
        0, 0, m_dockWidth, 400,
        m_mainOwner, nullptr, hInst, this);

    return m_hwnd != nullptr;
}

void DockPanel::SetTitleText(const std::wstring& title) {
    m_title = title;
    if (m_hwnd) {
        SetWindowTextW(m_hwnd, m_title.c_str());
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void DockPanel::SetShowMoreButton(bool show) {
    m_showMoreBtn = show;
    UpdateChildLayout();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void DockPanel::SetChildContent(HWND hChild) {
    m_child = hChild;
    if (m_child) {
        SetParent(m_child, m_hwnd);
        UpdateChildLayout();
    }
}

void DockPanel::SetVisible(bool visible) {
    m_visible = visible;
    if (m_hwnd) {
        ShowWindow(m_hwnd, visible ? SW_SHOW : SW_HIDE);
    }
    if (onLayoutChanged) onLayoutChanged();
}

void DockPanel::SetTheme(AppTheme theme) {
    m_theme = theme;
    if (m_hwnd) {
        ApplyWindowDarkTitleBar(m_hwnd, theme);
        InvalidateRect(m_hwnd, nullptr, TRUE);
    }
}

void DockPanel::SetDockSide(DockSide side, const RECT* floatRect) {
    if (m_side == side && side != DockSide::Floating) return;
    m_side = side;

    if (side == DockSide::Floating) {
        SetParent(m_hwnd, nullptr);
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_POPUP | WS_THICKFRAME | WS_CLIPCHILDREN | (m_visible ? WS_VISIBLE : 0));
        SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, WS_EX_TOOLWINDOW);
        SetWindowLongPtrW(m_hwnd, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(m_mainOwner));
        RECT rc = { 200, 150, 200 + m_dockWidth + 40, 620 };
        if (floatRect) rc = *floatRect;
        SetWindowPos(m_hwnd, HWND_TOP, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
            SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetParent(m_hwnd, m_mainOwner);
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | (m_visible ? WS_VISIBLE : 0));
        SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, 0);
        SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
    UpdateChildLayout();
    InvalidateRect(m_hwnd, nullptr, TRUE);
    if (onLayoutChanged) onLayoutChanged();
}

void DockPanel::LayoutDocked(const RECT& rc) {
    if (!m_hwnd || m_side == DockSide::Floating) return;
    MoveWindow(m_hwnd, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, TRUE);
    UpdateChildLayout();
}

RECT DockPanel::GetContentRect() const {
    RECT rc = {};
    if (m_hwnd) GetClientRect(m_hwnd, &rc);
    rc.top += m_headerHeight;
    if (m_side == DockSide::Left && rc.right > rc.left + Sc(5)) rc.right -= Sc(5);
    else if (m_side == DockSide::Right && rc.right > rc.left + Sc(5)) rc.left += Sc(5);
    return rc;
}

void DockPanel::UpdateChildLayout() {
    if (!m_hwnd) return;
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    int w = rc.right - rc.left;
    m_btnClose = { w - Sc(24), Sc(4), w - Sc(4), m_headerHeight - Sc(4) };
    m_btnDockToggle = { w - Sc(48), Sc(4), w - Sc(28), m_headerHeight - Sc(4) };
    if (m_showMoreBtn) {
        m_btnMore = { w - Sc(72), Sc(4), w - Sc(52), m_headerHeight - Sc(4) };
        m_titleRight = w - Sc(78);
    } else {
        SetRectEmpty(&m_btnMore);
        m_titleRight = w - Sc(54);
    }

    if (m_child) {
        RECT cr = GetContentRect();
        MoveWindow(m_child, cr.left, cr.top, (std::max)(0L, cr.right - cr.left), (std::max)(0L, cr.bottom - cr.top), TRUE);
    }
}

void DockPanel::PaintHeader(HDC hdc) {
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    ThemeColors c = GetThemeColors(m_theme);

    RECT hdr = { 0, 0, rc.right, m_headerHeight };
    HBRUSH hb = CreateSolidBrush(c.bgPanelHeader);
    FillRect(hdc, &hdr, hb);
    DeleteObject(hb);

    HPEN pen = CreatePen(PS_SOLID, 1, c.border);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, 0, m_headerHeight - 1, nullptr);
    LineTo(hdc, rc.right, m_headerHeight - 1);

    HFONT oldF = (HFONT)SelectObject(hdc, m_font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, c.textPrimary);

    int titleLeft = Sc(8);
    if (m_iconType == DockIconType::List) {
        // 툴바의 '리스트' 아이콘과 동일한 형태로 통일
        int icx = Sc(15);
        int icy = m_headerHeight / 2;
        int penW = (std::max)(1, Sc(1));
        HPEN p = CreatePen(PS_SOLID, penW, c.textPrimary);
        HPEN oldP2 = (HPEN)SelectObject(hdc, p);
        HBRUSH oldB2 = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, icx - Sc(6), icy - Sc(6), icx + Sc(7), icy + Sc(7));
        MoveToEx(hdc, icx - Sc(1), icy - Sc(6), nullptr);
        LineTo(hdc, icx - Sc(1), icy + Sc(7));
        for (int dy : { -Sc(3), 0, Sc(3) }) {
            MoveToEx(hdc, icx - Sc(4), icy + dy, nullptr);
            LineTo(hdc, icx - Sc(2), icy + dy);
        }
        SelectObject(hdc, oldB2);
        SelectObject(hdc, oldP2);
        DeleteObject(p);
        titleLeft = Sc(27);
    }

    RECT titleRc = { titleLeft, 0, (std::max)(titleLeft + Sc(20), m_titleRight), m_headerHeight };
    DrawTextW(hdc, m_title.c_str(), -1, &titleRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    auto drawBtnHoverBg = [&](const RECT& br, int btnId) {
        if (m_hoverBtn == btnId) {
            HBRUSH hbr = CreateSolidBrush(c.bgTabHover);
            FillRect(hdc, &br, hbr);
            DeleteObject(hbr);
        }
    };

    HPEN iconPen = CreatePen(PS_SOLID, 1, c.textSecondary);
    HPEN oldIconPen = (HPEN)SelectObject(hdc, iconPen);
    HBRUSH oldIconBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

    // More ('...') button to the left of dock/float button
    if (m_showMoreBtn) {
        drawBtnHoverBg(m_btnMore, 1);
        int cx = (m_btnMore.left + m_btnMore.right) / 2;
        int cy = (m_btnMore.top + m_btnMore.bottom) / 2;
        HBRUSH dotBr = CreateSolidBrush(m_hoverBtn == 1 ? c.textPrimary : c.textSecondary);
        int r = (std::max)(1, Sc(1));
        for (int dx : { -Sc(4), 0, Sc(4) }) {
            RECT dotRc = { cx + dx - r, cy - r, cx + dx + r + 1, cy + r + 1 };
            FillRect(hdc, &dotRc, dotBr);
        }
        DeleteObject(dotBr);
    }

    // Dock/Float button
    {
        drawBtnHoverBg(m_btnDockToggle, 2);
        int cx = (m_btnDockToggle.left + m_btnDockToggle.right) / 2;
        int cy = (m_btnDockToggle.top + m_btnDockToggle.bottom) / 2;
        if (m_side == DockSide::Floating) {
            Rectangle(hdc, cx - Sc(5), cy - Sc(4), cx + Sc(6), cy + Sc(5));
            MoveToEx(hdc, cx - Sc(2), cy - Sc(4), nullptr);
            LineTo(hdc, cx - Sc(2), cy + Sc(5));
        } else {
            Rectangle(hdc, cx - Sc(5), cy - Sc(2), cx + Sc(3), cy + Sc(5));
            MoveToEx(hdc, cx - Sc(2), cy - Sc(5), nullptr);
            LineTo(hdc, cx + Sc(5), cy - Sc(5));
            LineTo(hdc, cx + Sc(5), cy + Sc(2));
        }
    }

    // Close button
    {
        drawBtnHoverBg(m_btnClose, 3);
        int cx = (m_btnClose.left + m_btnClose.right) / 2;
        int cy = (m_btnClose.top + m_btnClose.bottom) / 2;
        MoveToEx(hdc, cx - Sc(4), cy - Sc(4), nullptr);
        LineTo(hdc, cx + Sc(5), cy + Sc(5));
        MoveToEx(hdc, cx + Sc(4), cy - Sc(4), nullptr);
        LineTo(hdc, cx - Sc(5), cy + Sc(5));
    }

    SelectObject(hdc, oldIconBrush);
    SelectObject(hdc, oldIconPen);
    DeleteObject(iconPen);
    SelectObject(hdc, oldF);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

LRESULT CALLBACK DockPanel::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    DockPanel* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<DockPanel*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<DockPanel*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT DockPanel::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(m_hwnd, &ps);
        RECT rc = {};
        GetClientRect(m_hwnd, &rc);
        ThemeColors c = GetThemeColors(m_theme);
        HBRUSH bg = CreateSolidBrush(c.bgPanel);
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);

        PaintHeader(hdc);

        if (m_side == DockSide::Left || m_side == DockSide::Right) {
            HPEN pen = CreatePen(PS_SOLID, 1, c.border);
            HPEN oldP = (HPEN)SelectObject(hdc, pen);
            int bx = (m_side == DockSide::Left) ? (rc.right - 1) : 0;
            MoveToEx(hdc, bx, 0, nullptr);
            LineTo(hdc, bx, rc.bottom);
            SelectObject(hdc, oldP);
            DeleteObject(pen);
        }
        EndPaint(m_hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
        UpdateChildLayout();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return 0;
    case WM_SETCURSOR: {
        if (LOWORD(lp) == HTCLIENT && m_side != DockSide::Floating) {
            POINT pt = {};
            GetCursorPos(&pt);
            ScreenToClient(m_hwnd, &pt);
            RECT rc = {};
            GetClientRect(m_hwnd, &rc);
            bool onEdge = (m_side == DockSide::Left && pt.x >= rc.right - Sc(5)) ||
                          (m_side == DockSide::Right && pt.x <= Sc(5));
            if (onEdge) {
                SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                return TRUE;
            }
        }
        break;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        RECT rc = {};
        GetClientRect(m_hwnd, &rc);

        if (m_side != DockSide::Floating) {
            bool onEdge = (m_side == DockSide::Left && pt.x >= rc.right - Sc(5)) ||
                          (m_side == DockSide::Right && pt.x <= Sc(5));
            if (onEdge) {
                m_resizing = true;
                m_resizeStartWidth = m_dockWidth;
                GetCursorPos(&m_dragStartScreen);
                SetCapture(m_hwnd);
                return 0;
            }
        }

        if (pt.y < m_headerHeight) {
            if (m_showMoreBtn && PtInRect(&m_btnMore, pt)) {
                if (onMoreClicked) {
                    RECT sr = m_btnMore;
                    MapWindowPoints(m_hwnd, nullptr, reinterpret_cast<LPPOINT>(&sr), 2);
                    onMoreClicked(sr);
                }
                return 0;
            }
            if (PtInRect(&m_btnClose, pt)) {
                SetVisible(false);
                if (onCloseRequested) onCloseRequested();
                return 0;
            }
            if (PtInRect(&m_btnDockToggle, pt)) {
                if (m_side == DockSide::Floating) {
                    SetDockSide(DockSide::Left);
                } else {
                    RECT wr = {};
                    GetWindowRect(m_hwnd, &wr);
                    OffsetRect(&wr, Sc(30), Sc(30));
                    SetDockSide(DockSide::Floating, &wr);
                }
                return 0;
            }
            m_dragging = true;
            GetCursorPos(&m_dragStartScreen);
            RECT wr = {};
            GetWindowRect(m_hwnd, &wr);
            m_dragOffset = { m_dragStartScreen.x - wr.left, m_dragStartScreen.y - wr.top };
            SetCapture(m_hwnd);
            return 0;
        }
        break;
    }
    case WM_MOUSEMOVE: {
        if (!m_trackingMouse) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, m_hwnd, 0 };
            TrackMouseEvent(&tme);
            m_trackingMouse = true;
        }
        if (m_resizing) {
            POINT spt = {};
            GetCursorPos(&spt);
            int dx = spt.x - m_dragStartScreen.x;
            int newW = (m_side == DockSide::Left) ? (m_resizeStartWidth + dx) : (m_resizeStartWidth - dx);
            m_dockWidth = (std::max)(Sc(220), (std::min)(Sc(620), newW));
            if (onLayoutChanged) onLayoutChanged();
            return 0;
        }
        if (m_dragging) {
            POINT spt = {};
            GetCursorPos(&spt);
            if (m_side != DockSide::Floating) {
                if (abs(spt.x - m_dragStartScreen.x) > Sc(14) || abs(spt.y - m_dragStartScreen.y) > Sc(14)) {
                    RECT wr = {};
                    GetWindowRect(m_hwnd, &wr);
                    int w = wr.right - wr.left;
                    int h = wr.bottom - wr.top;
                    RECT fr = { spt.x - m_dragOffset.x, spt.y - m_dragOffset.y,
                                spt.x - m_dragOffset.x + w, spt.y - m_dragOffset.y + h };
                    SetDockSide(DockSide::Floating, &fr);
                    SetCapture(m_hwnd);
                }
            } else {
                SetWindowPos(m_hwnd, nullptr, spt.x - m_dragOffset.x, spt.y - m_dragOffset.y,
                    0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
            if (onDragMove) onDragMove(spt, this);
            return 0;
        }
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        int ht = 0;
        if (pt.y < m_headerHeight) {
            if (m_showMoreBtn && PtInRect(&m_btnMore, pt)) ht = 1;
            else if (PtInRect(&m_btnDockToggle, pt)) ht = 2;
            else if (PtInRect(&m_btnClose, pt)) ht = 3;
        }
        if (ht != m_hoverBtn) {
            m_hoverBtn = ht;
            RECT hdr = { 0, 0, 4096, m_headerHeight };
            InvalidateRect(m_hwnd, &hdr, FALSE);
        }
        break;
    }
    case WM_MOUSELEAVE:
        m_trackingMouse = false;
        if (m_hoverBtn != 0) {
            m_hoverBtn = 0;
            RECT hdr = { 0, 0, 4096, m_headerHeight };
            InvalidateRect(m_hwnd, &hdr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP: {
        if (m_resizing) {
            m_resizing = false;
            ReleaseCapture();
            return 0;
        }
        if (m_dragging) {
            m_dragging = false;
            ReleaseCapture();
            if (onDragEnd) onDragEnd();
            if (m_side == DockSide::Floating && onDropCheck) {
                POINT spt = {};
                GetCursorPos(&spt);
                DockSide target = onDropCheck(spt, this);
                if (target != DockSide::Floating) {
                    SetDockSide(target);
                }
            }
            return 0;
        }
        break;
    }
    case WM_DESTROY:
        if (m_font) { DeleteObject(m_font); m_font = nullptr; }
        return 0;
    }
    return DefWindowProcW(m_hwnd, msg, wp, lp);
}
