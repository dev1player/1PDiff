#include "UiShortcutGrid.h"
#include "UiI18n.h"
#include <windowsx.h>
#include <algorithm>

namespace {
const wchar_t* kGridClass = L"UiShortcutGridWindow";
int RowH()   { return Sc(34); }
int NameW()  { return Sc(156); }
int KeyW()   { return Sc(142); }
}

bool UiShortcutGrid::Create(HWND parent, int x, int y, int w, int h, HFONT font) {
    m_parent = parent;
    m_font = font;
    HINSTANCE hInst = GetModuleHandleW(nullptr);

    static bool registered = false;
    if (!registered) {
        registered = true;
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kGridClass;
        wc.style = CS_HREDRAW | CS_VREDRAW;
        RegisterClassExW(&wc);
    }

    const int sbW = Sc(12);
    m_hwnd = CreateWindowExW(0, kGridClass, L"", WS_CHILD | WS_TABSTOP,
        x, y, w - sbW, h, parent, nullptr, hInst, this);
    if (!m_hwnd) return false;

    m_scroll.Create(parent, hInst);
    MoveWindow(m_scroll.GetHwnd(), x + w - sbW, y, sbW, h, FALSE);
    m_scroll.onScrollTo = [this](int newPos) {
        m_scrollY = newPos;
        InvalidateRect(m_hwnd, nullptr, FALSE);
    };
    return true;
}

void UiShortcutGrid::SetRows(std::vector<UiShortcutRow>* rows) {
    m_rows = rows;
    ResetState();
}

void UiShortcutGrid::SetTheme(AppTheme theme) {
    m_theme = theme;
    m_scroll.SetTheme(theme, false);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, TRUE);
}

void UiShortcutGrid::SetVisible(bool visible) {
    m_visible = visible;
    if (m_hwnd) ShowWindow(m_hwnd, visible ? SW_SHOW : SW_HIDE);
    if (visible) SyncScrollbar();
    else if (m_scroll.GetHwnd()) ShowWindow(m_scroll.GetHwnd(), SW_HIDE);
    if (!visible) EndEdit();
}

void UiShortcutGrid::ResetState() {
    m_conflicts.assign(m_rows ? m_rows->size() : 0, Conflict());
    m_editRow = m_editSlot = -1;
    m_scrollY = 0;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, TRUE);
    if (m_visible) SyncScrollbar();
}

void UiShortcutGrid::EndEdit() {
    m_editRow = m_editSlot = -1;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, TRUE);
}

void UiShortcutGrid::SyncScrollbar() {
    if (!m_hwnd || !m_scroll.GetHwnd() || !m_rows) return;
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    int visH = rc.bottom - rc.top;
    int totalH = (int)m_rows->size() * RowH();
    m_scroll.SetScrollInfo(totalH, visH, m_scrollY);
}

bool UiShortcutGrid::HandleKey(UINT vk) {
    if (m_editRow < 0) return false;
    if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU ||
        vk == VK_LCONTROL || vk == VK_RCONTROL ||
        vk == VK_LSHIFT || vk == VK_RSHIFT ||
        vk == VK_LMENU || vk == VK_RMENU) {
        return true;                       // 조합키 단독 입력은 무시하되 이벤트는 소비
    }
    UINT mods = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000) mods |= MOD_CONTROL;
    if (GetKeyState(VK_MENU) & 0x8000)    mods |= MOD_ALT;
    if (GetKeyState(VK_SHIFT) & 0x8000)   mods |= MOD_SHIFT;
    ApplyCapturedKey(mods, vk);
    return true;
}

void UiShortcutGrid::ApplyCapturedKey(UINT mods, UINT vk) {
    if (!m_rows || m_editRow < 0 || m_editRow >= (int)m_rows->size()) { EndEdit(); return; }
    auto& rows = *m_rows;

    if (mods == 0 && vk == VK_BACK) {                       // 비우기
        if (m_editSlot == 0) { rows[m_editRow].key1 = KeyChord(); m_conflicts[m_editRow].red1 = false; }
        else                 { rows[m_editRow].key2 = KeyChord(); m_conflicts[m_editRow].red2 = false; }
        EndEdit();
        return;
    }
    if (mods == 0 && vk == VK_ESCAPE) { EndEdit(); return; }   // 취소

    KeyChord chord; chord.modifiers = mods; chord.vk = vk;
    bool conflictFound = false;
    for (size_t r = 0; r < rows.size(); ++r) {
        if (!((int)r == m_editRow && m_editSlot == 0)) {
            if (!rows[r].key1.IsEmpty() && rows[r].key1 == chord) {
                rows[r].key1 = KeyChord(); m_conflicts[r].red1 = true; conflictFound = true;
            }
        }
        if (!((int)r == m_editRow && m_editSlot == 1)) {
            if (!rows[r].key2.IsEmpty() && rows[r].key2 == chord) {
                rows[r].key2 = KeyChord(); m_conflicts[r].red2 = true; conflictFound = true;
            }
        }
    }
    if (m_editSlot == 0) { rows[m_editRow].key1 = chord; m_conflicts[m_editRow].red1 = conflictFound; }
    else                 { rows[m_editRow].key2 = chord; m_conflicts[m_editRow].red2 = conflictFound; }
    EndEdit();
}

void UiShortcutGrid::Paint(HDC hdc) {
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, bmp);

    const ThemeColors& c = GetThemeColors(m_theme);
    HBRUSH bgB = CreateSolidBrush(c.bgEditor);
    FillRect(memDC, &rc, bgB);
    DeleteObject(bgB);

    HFONT oldF = (HFONT)SelectObject(memDC, m_font);
    SetBkMode(memDC, TRANSPARENT);

    const int rowH = RowH(), nameW = NameW(), keyW = KeyW();
    int y = -m_scrollY;
    if (m_rows) {
        for (size_t i = 0; i < m_rows->size(); ++i, y += rowH) {
            if (!(y + rowH > 0 && y < h)) continue;
            const UiShortcutRow& row = (*m_rows)[i];
            const Conflict& cf = m_conflicts[i];

            RECT rName = { Sc(2), y, nameW - Sc(8), y + rowH };
            SetTextColor(memDC, c.textPrimary);
            DrawTextW(memDC, row.name.c_str(), -1, &rName, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            auto drawBox = [&](int left, int right, const std::wstring& txt, bool isRed, bool isEditing) {
                RECT box = { left, y + Sc(4), right, y + rowH - Sc(4) };
                COLORREF boxBg = isEditing ? c.accent : (isRed ? c.conflictRed : c.bgControl);
                HBRUSH cb = CreateSolidBrush(boxBg);
                FillRect(memDC, &box, cb);
                DeleteObject(cb);

                HPEN bPen = CreatePen(PS_SOLID, 1, isEditing ? c.accent : c.border);
                HPEN oldBP = (HPEN)SelectObject(memDC, bPen);
                HBRUSH oldBB = (HBRUSH)SelectObject(memDC, GetStockObject(NULL_BRUSH));
                Rectangle(memDC, box.left, box.top, box.right, box.bottom);
                SelectObject(memDC, oldBB);
                SelectObject(memDC, oldBP);
                DeleteObject(bPen);

                SetTextColor(memDC, isEditing ? RGB(255, 255, 255) : (isRed ? c.conflictText : c.textPrimary));
                RECT tr = box;
                tr.left += Sc(8); tr.right -= Sc(8);
                DrawTextW(memDC, txt.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            };

            bool ed1 = ((int)i == m_editRow && m_editSlot == 0);
            bool ed2 = ((int)i == m_editRow && m_editSlot == 1);
            drawBox(nameW, nameW + keyW - Sc(8), ed1 ? Tr(L"키 입력...") : KeyChordToString(row.key1), cf.red1, ed1);
            drawBox(nameW + keyW, w - Sc(6), ed2 ? Tr(L"키 입력...") : KeyChordToString(row.key2), cf.red2, ed2);
        }
    }

    SelectObject(memDC, oldF);
    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(bmp);
    DeleteDC(memDC);
}

LRESULT CALLBACK UiShortcutGrid::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    UiShortcutGrid* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<UiShortcutGrid*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<UiShortcutGrid*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self && self->m_hwnd == hwnd) return self->HandleMessage(msg, wp, lp);
    if (self && msg == WM_NCCREATE) { self->m_hwnd = hwnd; return TRUE; }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT UiShortcutGrid::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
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
    case WM_LBUTTONDOWN: {
        SetFocus(m_hwnd);
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (m_rows && x >= NameW()) {
            int row = (y + m_scrollY) / RowH();
            if (row >= 0 && row < (int)m_rows->size()) {
                m_editRow = row;
                m_editSlot = (x < NameW() + KeyW()) ? 0 : 1;
                InvalidateRect(m_hwnd, nullptr, TRUE);
            }
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (!m_rows) return 0;
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        RECT rc = {};
        GetClientRect(m_hwnd, &rc);
        int contentH = (int)m_rows->size() * RowH();
        int maxScroll = std::max<int>(0, contentH - (rc.bottom - rc.top));
        m_scrollY = (std::max)(0, (std::min)(maxScroll, m_scrollY - (delta / 120) * RowH()));
        InvalidateRect(m_hwnd, nullptr, TRUE);
        SyncScrollbar();
        return 0;
    }
    case WM_KILLFOCUS:
        return 0;
    }
    return DefWindowProcW(m_hwnd, msg, wp, lp);
}
