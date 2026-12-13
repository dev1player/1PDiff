#include "UiDialog.h"
#include <windowsx.h>
#include <algorithm>

namespace {
const wchar_t* kUiDialogClass = L"UiDialogWindow";

HFONT MakeFont(int heightPx, int weight, const wchar_t* face, BYTE pitchFamily) {
    return CreateFontW(-heightPx, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        pitchFamily, face);
}
} // namespace

LRESULT CALLBACK UiDialog::StaticProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    UiDialog* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<UiDialog*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        if (self) self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<UiDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void UiDialog::CreateResources() {
    const ThemeColors& c = Colors();
    m_font     = MakeFont(Sc(13), FW_NORMAL, L"맑은 고딕", DEFAULT_PITCH | FF_SWISS);
    m_fontBold = MakeFont(Sc(13), FW_BOLD,   L"맑은 고딕", DEFAULT_PITCH | FF_SWISS);
    m_fontMono = MakeFont(Sc(13), FW_NORMAL, L"Consolas", FIXED_PITCH | FF_MODERN);
    m_bgBrush   = CreateSolidBrush(c.bgPanel);
    m_editBrush = CreateSolidBrush(c.bgControl);
}

void UiDialog::DestroyResources() {
    OnDestroyResources();
    if (m_font)      { DeleteObject(m_font);      m_font = nullptr; }
    if (m_fontBold)  { DeleteObject(m_fontBold);  m_fontBold = nullptr; }
    if (m_fontMono)  { DeleteObject(m_fontMono);  m_fontMono = nullptr; }
    if (m_bgBrush)   { DeleteObject(m_bgBrush);   m_bgBrush = nullptr; }
    if (m_editBrush) { DeleteObject(m_editBrush); m_editBrush = nullptr; }
}

void UiDialog::ChangeTheme(AppTheme theme) {
    m_theme = theme;
    const ThemeColors& c = Colors();
    if (m_bgBrush)   DeleteObject(m_bgBrush);
    if (m_editBrush) DeleteObject(m_editBrush);
    m_bgBrush   = CreateSolidBrush(c.bgPanel);
    m_editBrush = CreateSolidBrush(c.bgControl);
    if (m_hwnd) {
        ApplyWindowDarkTitleBar(m_hwnd, m_theme);
        OnThemeChanged();
        RedrawWindow(m_hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
}

POINT UiDialog::ContentPoint(LPARAM lp) const {
    POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
    return pt;
}

HWND UiDialog::AddChild(const wchar_t* cls, const wchar_t* text, DWORD style,
                        int x, int y, int w, int h, int id, HFONT font) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
        x, y, w, h, m_hwnd, reinterpret_cast<HMENU>((INT_PTR)id),
        reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(m_hwnd, GWLP_HINSTANCE)), nullptr);
    if (c && font) SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
    return c;
}

HWND UiDialog::AddButton(int id, const wchar_t* text, int x, int y, int w, int h) {
    HWND b = AddChild(L"BUTTON", text, WS_TABSTOP | BS_OWNERDRAW, x, y, w, h, id, m_font);
    AttachFlatButtonHover(b);
    return b;
}

HWND UiDialog::AddEdit(int id, int x, int y, int w, int h, HFONT font, DWORD extraStyle) {
    return AddChild(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | extraStyle, x, y, w, h, id, font ? font : m_font);
}

int UiDialog::RunModal(HWND parent) {
    m_done = false;
    m_result = IDCANCEL;

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        registered = true;
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = StaticProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kUiDialogClass;
        RegisterClassExW(&wc);
    }

    CreateResources();
    OnPrepare();

    // 윈도우 기본 제목 표시줄(+ 시스템 메뉴/닫기 버튼). 창은 새로 그리지 않고 OS 것을 그대로 쓴다.
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    const DWORD exStyle = WS_EX_DLGMODALFRAME;
    RECT wr = { 0, 0, m_contentW, m_contentH };
    AdjustWindowRectEx(&wr, style, FALSE, exStyle);
    int w = wr.right - wr.left;
    int h = wr.bottom - wr.top;

    RECT pr = {};
    if (parent && IsWindow(parent)) GetWindowRect(parent, &pr);
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &pr, 0);
    int x = pr.left + ((pr.right - pr.left) - w) / 2;
    int y = pr.top + ((pr.bottom - pr.top) - h) / 2;

    m_hwnd = CreateWindowExW(exStyle, kUiDialogClass, m_title.c_str(), style,
        x, y, w, h, parent, nullptr, hInst, this);
    if (!m_hwnd) {
        DestroyResources();
        return IDCANCEL;
    }
    ApplyWindowDarkTitleBar(m_hwnd, m_theme);

    OnCreateControls();

    const bool disableParent = parent && IsWindow(parent);
    if (disableParent) EnableWindow(parent, FALSE);
    ShowWindow(m_hwnd, SW_SHOW);
    UpdateWindow(m_hwnd);

    MSG msg;
    while (!m_done) {
        BOOL r = GetMessageW(&msg, nullptr, 0, 0);
        if (r == 0) {                       // WM_QUIT: 앱 종료 요청을 삼키지 말고 다시 올린다
            PostQuitMessage((int)msg.wParam);
            break;
        }
        if (r == -1) break;
        if ((msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) && OnKey((UINT)msg.wParam)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (disableParent) {
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
    HWND hwnd = m_hwnd;
    DestroyWindow(hwnd);                    // WM_NCDESTROY 에서 m_hwnd 를 비운다
    DestroyResources();
    m_hwnd = nullptr;
    return m_result;
}

void UiDialog::PaintAll(HDC hdc) {
    RECT rc = {};
    GetClientRect(m_hwnd, &rc);
    const int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) return;
    const ThemeColors& c = Colors();

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);

    HBRUSH bg = CreateSolidBrush(c.bgPanel);
    FillRect(mem, &rc, bg);
    DeleteObject(bg);

    int saved = SaveDC(mem);
    SelectObject(mem, m_font);
    SetBkMode(mem, TRANSPARENT);
    OnPaintContent(mem, rc);
    RestoreDC(mem, saved);

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

LRESULT UiDialog::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    const HWND hwnd = m_hwnd;     // WM_NCDESTROY 에서 m_hwnd 를 비우므로 기본 처리용으로 보관
    // --- 서브클래스가 먼저 처리 ---
    LRESULT result = 0;
    if (OnMessage(msg, wp, lp, result)) return result;

    // --- 공통 기본 동작 ---
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(m_hwnd, &ps);
        PaintAll(hdc);
        EndPaint(m_hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        const ThemeColors& c = Colors();
        SetTextColor(hdc, c.textPrimary);
        SetBkColor(hdc, c.bgControl);
        return (LRESULT)m_editBrush;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        const ThemeColors& c = Colors();
        SetTextColor(hdc, c.textPrimary);
        SetBkColor(hdc, c.bgPanel);
        return (LRESULT)m_bgBrush;
    }
    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (dis && dis->CtlType == ODT_BUTTON) {
            HFONT oldF = (HFONT)SelectObject(dis->hDC, m_font);      // 버튼 글자도 대화상자 폰트로 통일
            DrawFlatButtonBase(dis, m_theme, IsPrimaryButton((int)dis->CtlID), false, false);
            SelectObject(dis->hDC, oldF);
            return TRUE;
        }
        break;
    }
    case WM_CLOSE:
        OnCloseRequested();
        return 0;
    case WM_NCDESTROY:
        m_hwnd = nullptr;
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
