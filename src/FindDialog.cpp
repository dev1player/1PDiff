#include "FindDialog.h"
#include "ui/UiI18n.h"
#include "ui/UiControls.h"

static const wchar_t* kDiffFindClass = L"1PDiffFindPopup";

enum {
    IDC_DF_EDIT = 3101,
    IDC_DF_BTN_NEXT = 3102,
    IDC_DF_BTN_PREV = 3103,
    IDC_DF_CHK_CASE = 3104
};

bool FindDialog::Create(HWND hOwner, HINSTANCE hInst) {
    m_owner = hOwner;
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kDiffFindClass;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassExW(&wc);

    m_font = CreateFontW(-Sc(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"맑은 고딕");

    m_hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_CONTROLPARENT,
        kDiffFindClass, Tr(L"텍스트 찾기"),
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        Sc(260), Sc(180), Sc(470), Sc(122),
        hOwner, nullptr, hInst, this);
    if (!m_hwnd) return false;

    auto setF = [&](HWND h) { SendMessageW(h, WM_SETFONT, (WPARAM)m_font, TRUE); };

    m_lblFind = CreateWindowExW(0, L"STATIC", Tr(L"찾기"),
        WS_CHILD | WS_VISIBLE, Sc(12), Sc(16), Sc(42), Sc(22), m_hwnd, nullptr, hInst, nullptr);
    m_editFind = CreateWindowExW(0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        Sc(58), Sc(16), Sc(230), Sc(21), m_hwnd, (HMENU)IDC_DF_EDIT, hInst, nullptr);
    m_btnNext = CreateWindowExW(0, L"BUTTON", Tr(L"다음 찾기"),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        Sc(298), Sc(12), Sc(76), Sc(28), m_hwnd, (HMENU)IDC_DF_BTN_NEXT, hInst, nullptr);
    m_btnPrev = CreateWindowExW(0, L"BUTTON", Tr(L"이전 찾기"),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        Sc(378), Sc(12), Sc(76), Sc(28), m_hwnd, (HMENU)IDC_DF_BTN_PREV, hInst, nullptr);
    m_chkCase = CreateWindowExW(0, L"BUTTON", Tr(L"대소문자 구분"),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        Sc(58), Sc(48), Sc(140), Sc(22), m_hwnd, (HMENU)IDC_DF_CHK_CASE, hInst, nullptr);

    setF(m_lblFind); setF(m_editFind); setF(m_btnNext); setF(m_btnPrev); setF(m_chkCase);
    AttachFlatButtonHover(m_btnNext);
    AttachFlatButtonHover(m_btnPrev);

    SetTheme(m_theme);
    return true;
}

void FindDialog::Show() {
    if (!m_hwnd) return;
    if (m_owner && IsWindow(m_owner)) {
        RECT pr = {}, mr = {};
        GetWindowRect(m_owner, &pr);
        GetWindowRect(m_hwnd, &mr);
        int x = pr.right - (mr.right - mr.left) - Sc(36);
        int y = pr.top + Sc(84);
        SetWindowPos(m_hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    ShowWindow(m_hwnd, SW_SHOW);
    SetFocus(m_editFind);
    SendMessageW(m_editFind, EM_SETSEL, 0, -1);
}

void FindDialog::Hide() {
    if (m_hwnd) ShowWindow(m_hwnd, SW_HIDE);
}

void FindDialog::SetTheme(AppTheme theme) {
    m_theme = theme;
    if (m_bgBrush) DeleteObject(m_bgBrush);
    if (m_editBrush) DeleteObject(m_editBrush);
    ThemeColors c = GetThemeColors(theme);
    m_bgBrush = CreateSolidBrush(c.bgPanel);
    m_editBrush = CreateSolidBrush(c.bgControl);
    if (m_hwnd) {
        ApplyWindowDarkTitleBar(m_hwnd, theme);
        InvalidateRect(m_hwnd, nullptr, TRUE);
    }
}

std::wstring FindDialog::GetEditText(HWND hEdit) const {
    int len = GetWindowTextLengthW(hEdit);
    std::wstring s(len, 0);
    if (len > 0) GetWindowTextW(hEdit, &s[0], len + 1);
    return s;
}

LRESULT CALLBACK FindDialog::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    FindDialog* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<FindDialog*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<FindDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT FindDialog::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (dis && dis->CtlType == ODT_BUTTON) {
            if (dis->CtlID == IDC_DF_CHK_CASE) {
                HFONT of = (HFONT)SelectObject(dis->hDC, m_font);
                UiDrawCheckBox(dis, m_theme, m_matchCase, GetThemeColors(m_theme).bgPanel);
                SelectObject(dis->hDC, of);
                return TRUE;
            }
            DrawFlatButtonBase(dis, m_theme, dis->CtlID == IDC_DF_BTN_NEXT, false, false);
            return TRUE;
        }
        break;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        ThemeColors c = GetThemeColors(m_theme);
        SetTextColor(hdc, c.textPrimary);
        SetBkColor(hdc, c.bgPanel);
        return (LRESULT)m_bgBrush;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        ThemeColors c = GetThemeColors(m_theme);
        SetTextColor(hdc, c.textPrimary);
        SetBkColor(hdc, c.bgControl);
        return (LRESULT)m_editBrush;
    }
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wp;
        RECT rc = {};
        GetClientRect(m_hwnd, &rc);
        FillRect(hdc, &rc, m_bgBrush);
        ThemeColors c = GetThemeColors(m_theme);
        HPEN pen = CreatePen(PS_SOLID, 1, c.border);
        HPEN oldP = (HPEN)SelectObject(hdc, pen);
        HBRUSH oldB = (HBRUSH)SelectObject(hdc, m_editBrush ? m_editBrush : GetStockObject(NULL_BRUSH));
        Rectangle(hdc, Sc(54), Sc(13), Sc(292), Sc(40));
        SelectObject(hdc, oldB);
        SelectObject(hdc, oldP);
        DeleteObject(pen);
        return 1;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_DF_BTN_NEXT || id == IDOK) {
            if (onFind) onFind(GetEditText(m_editFind), true, m_matchCase);
            return 0;
        }
        if (id == IDC_DF_BTN_PREV) {
            if (onFind) onFind(GetEditText(m_editFind), false, m_matchCase);
            return 0;
        }
        if (id == IDC_DF_CHK_CASE) {
            m_matchCase = !m_matchCase;
            InvalidateRect(m_chkCase, nullptr, FALSE);
            return 0;
        }
        if (id == IDCANCEL) {
            Hide();
            return 0;
        }
        return 0;
    }
    case WM_CLOSE:
        Hide();
        return 0;
    case WM_DESTROY:
        if (m_font) { DeleteObject(m_font); m_font = nullptr; }
        if (m_bgBrush) { DeleteObject(m_bgBrush); m_bgBrush = nullptr; }
        if (m_editBrush) { DeleteObject(m_editBrush); m_editBrush = nullptr; }
        return 0;
    }
    return DefWindowProcW(m_hwnd, msg, wp, lp);
}

void FindDialog::RefreshTexts() {
    if (!m_hwnd) return;
    SetWindowTextW(m_hwnd, Tr(L"텍스트 찾기"));
    SetWindowTextW(m_lblFind, Tr(L"찾기"));
    SetWindowTextW(m_btnNext, Tr(L"다음 찾기"));
    SetWindowTextW(m_btnPrev, Tr(L"이전 찾기"));
    SetWindowTextW(m_chkCase, Tr(L"대소문자 구분"));
    InvalidateRect(m_hwnd, nullptr, TRUE);
}
