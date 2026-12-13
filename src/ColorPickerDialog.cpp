#include "ColorPickerDialog.h"
#include "ui/UiI18n.h"
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

enum {
    IDC_CP_HEX = 5001,
    IDC_CP_R,
    IDC_CP_G,
    IDC_CP_B,
    IDC_CP_BTN_DEFAULT,
    IDC_CP_BTN_EYEDROP,
    IDC_CP_BTN_ADDCUSTOM,
    IDC_CP_BTN_OK,
    IDC_CP_BTN_CANCEL
};

// 논리 크기(96dpi 기준). 모든 좌표는 아래 함수에서 Sc() 로 한 번에 스케일한다.
static const int kLogicalW = 488;
static const int kLogicalH = 314;

static const COLORREF kPresets[35] = {
    RGB(0x00,0x00,0x00), RGB(0x40,0x40,0x40), RGB(0x80,0x80,0x80), RGB(0xBF,0xBF,0xBF), RGB(0xFF,0xFF,0xFF),
    RGB(0xFE,0xF3,0xC7), RGB(0x50,0xFA,0x7B), RGB(0x8B,0xE9,0xFD), RGB(0xBD,0x93,0xF9), RGB(0xFF,0x79,0xC6),
    RGB(0x1E,0x40,0xAF), RGB(0x25,0x63,0xEB), RGB(0x60,0xA5,0xFA), RGB(0x38,0xBD,0xF8), RGB(0x81,0x8C,0xF8),
    RGB(0x7C,0x3A,0xED), RGB(0x2D,0xD4,0xBF), RGB(0x16,0xA3,0x4A), RGB(0x15,0x80,0x3D), RGB(0xFF,0xB8,0x6C),
    RGB(0xFB,0xBF,0x24), RGB(0xF5,0x9E,0x0B), RGB(0xD9,0x77,0x06), RGB(0xB4,0x53,0x09), RGB(0xEA,0x58,0x0C),
    RGB(0xDC,0x26,0x26), RGB(0xE1,0x1D,0x48), RGB(0x88,0x13,0x37), RGB(0x4C,0x05,0x19), RGB(0x1A,0x1A,0x1A),
    RGB(0xFF,0x00,0x00), RGB(0x00,0xFF,0x00), RGB(0x00,0x00,0xFF), RGB(0x00,0xFF,0xFF), RGB(0xFF,0x00,0xFF)
};

static COLORREF g_customColors[5] = { 0, 0, 0, 0, 0 };
static bool g_customHas[5] = { false, false, false, false, false };
static int g_customNext = 0;

static void RgbToHsv(COLORREF c, double& h, double& s, double& v) {
    double r = GetRValue(c) / 255.0;
    double g = GetGValue(c) / 255.0;
    double b = GetBValue(c) / 255.0;
    double mx = (std::max)(r, (std::max)(g, b));
    double mn = (std::min)(r, (std::min)(g, b));
    double d = mx - mn;
    v = mx;
    s = (mx > 0.0) ? (d / mx) : 0.0;
    if (d == 0.0) {
        h = 0.0;
    } else if (mx == r) {
        h = 60.0 * std::fmod((g - b) / d + 6.0, 6.0);
    } else if (mx == g) {
        h = 60.0 * ((b - r) / d + 2.0);
    } else {
        h = 60.0 * ((r - g) / d + 4.0);
    }
}

static COLORREF HsvToRgb(double h, double s, double v) {
    h = std::fmod(h + 360.0, 360.0);
    double c = v * s;
    double x = c * (1.0 - std::fabs(std::fmod(h / 60.0, 2.0) - 1.0));
    double m = v - c;
    double r = 0, g = 0, b = 0;
    if (h < 60)       { r = c; g = x; b = 0; }
    else if (h < 120) { r = x; g = c; b = 0; }
    else if (h < 180) { r = 0; g = c; b = x; }
    else if (h < 240) { r = 0; g = x; b = c; }
    else if (h < 300) { r = x; g = 0; b = c; }
    else              { r = c; g = 0; b = x; }
    auto toB = [](double f) {
        int iv = (int)std::lround(f * 255.0);
        return (BYTE)(std::max)(0, (std::min)(255, iv));
    };
    return RGB(toB(r + m), toB(g + m), toB(b + m));
}

static RECT SvRect()  { RECT r = { Sc(208), Sc(18),  Sc(208) + Sc(264), Sc(18) + Sc(156) }; return r; }
static RECT HueRect() { RECT r = { Sc(274), Sc(188), Sc(274) + Sc(198), Sc(188) + Sc(12) };  return r; }

static RECT PresetRect(int idx) {
    int r = idx / 5, col = idx % 5;
    int x = Sc(16) + col * Sc(33);
    int y = Sc(18) + r * Sc(27);
    RECT rc = { x, y, x + Sc(28), y + Sc(21) };
    return rc;
}

static RECT CustomRect(int idx) {
    int x = Sc(16) + idx * Sc(33);
    int y = Sc(18 + 208);
    RECT rc = { x, y, x + Sc(28), y + Sc(21) };
    return rc;
}

ColorPickerDialog::Result ColorPickerDialog::ShowModal(HWND hParent, HINSTANCE, AppTheme theme,
                                                       COLORREF initialColor, bool isBackColor) {
    m_isBackColor = isBackColor;
    m_isDefault = false;
    m_eyedropper = false;
    m_dragSv = m_dragHue = false;
    m_svHue = -1.0;
    SetRgb(initialColor, false);

    SetTitle(Tr(L"색상 선택"));
    SetTheme(theme);
    SetContentSize(Sc(kLogicalW), Sc(kLogicalH));
    int r = RunModal(hParent);
    return Result{ r == IDOK, (r == IDOK) && m_isDefault, m_color };
}

bool ColorPickerDialog::IsPrimaryButton(int id) const { return id == IDC_CP_BTN_OK; }

void ColorPickerDialog::OnCreateControls() {
    auto mkEdit = [&](int id, int x, int y, int w, int h, HFONT f) {
        return AddEdit(id, Sc(x) + Sc(2), Sc(y) + Sc(5), Sc(w) - Sc(4), Sc(h) - Sc(10), f, ES_CENTER);
    };
    m_editHex = mkEdit(IDC_CP_HEX, 208, 216, 96, 28, FontMono());
    m_editR   = mkEdit(IDC_CP_R,   312, 216, 48, 28, FontNormal());
    m_editG   = mkEdit(IDC_CP_G,   366, 216, 48, 28, FontNormal());
    m_editB   = mkEdit(IDC_CP_B,   420, 216, 52, 28, FontNormal());

    // "기본값 / 색상 없음" 과 스포이트 버튼은 직접 그리므로 글자를 비워 둔다
    AddButton(IDC_CP_BTN_DEFAULT,   L"",     Sc(16),  Sc(266), Sc(160), Sc(28));
    AddButton(IDC_CP_BTN_EYEDROP,   L"",     Sc(240), Sc(182), Sc(24),  Sc(24));
    AddButton(IDC_CP_BTN_ADDCUSTOM, Tr(L"추가"), Sc(208), Sc(266), Sc(60),  Sc(28));
    AddButton(IDC_CP_BTN_OK,        Tr(L"확인"), Sc(344), Sc(266), Sc(60),  Sc(28));
    AddButton(IDC_CP_BTN_CANCEL,    Tr(L"취소"), Sc(412), Sc(266), Sc(60),  Sc(28));

    UpdateInputsFromColor();
}

void ColorPickerDialog::OnDestroyResources() {
    if (m_svBmp) { DeleteObject(m_svBmp); m_svBmp = nullptr; }
    if (m_hueBmp) { DeleteObject(m_hueBmp); m_hueBmp = nullptr; }
    m_svHue = -1.0;
}

void ColorPickerDialog::SetRgb(COLORREF col, bool updateInputs) {
    m_color = col;
    RgbToHsv(col, m_h, m_s, m_v);
    if (updateInputs) UpdateInputsFromColor();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void ColorPickerDialog::SetHsv(double h, double s, double v, bool updateInputs) {
    m_h = std::fmod(h + 360.0, 360.0);
    m_s = (std::max)(0.0, (std::min)(1.0, s));
    m_v = (std::max)(0.0, (std::min)(1.0, v));
    m_color = HsvToRgb(m_h, m_s, m_v);
    if (updateInputs) UpdateInputsFromColor();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void ColorPickerDialog::UpdateInputsFromColor() {
    if (!m_editHex) return;
    m_suppressEdit = true;
    wchar_t hexBuf[16] = {};
    swprintf_s(hexBuf, L"#%02X%02X%02X", GetRValue(m_color), GetGValue(m_color), GetBValue(m_color));
    SetWindowTextW(m_editHex, hexBuf);
    SetWindowTextW(m_editR, std::to_wstring(GetRValue(m_color)).c_str());
    SetWindowTextW(m_editG, std::to_wstring(GetGValue(m_color)).c_str());
    SetWindowTextW(m_editB, std::to_wstring(GetBValue(m_color)).c_str());
    m_suppressEdit = false;
}

void ColorPickerDialog::UpdateColorFromHex() {
    if (m_suppressEdit) return;
    wchar_t buf[32] = {};
    GetWindowTextW(m_editHex, buf, 32);
    std::wstring s(buf);
    if (!s.empty() && s[0] == L'#') s = s.substr(1);
    if (s.size() == 6) {
        try {
            unsigned long v = std::stoul(s, nullptr, 16);
            m_color = RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
            RgbToHsv(m_color, m_h, m_s, m_v);
            m_suppressEdit = true;
            SetWindowTextW(m_editR, std::to_wstring(GetRValue(m_color)).c_str());
            SetWindowTextW(m_editG, std::to_wstring(GetGValue(m_color)).c_str());
            SetWindowTextW(m_editB, std::to_wstring(GetBValue(m_color)).c_str());
            m_suppressEdit = false;
            InvalidateRect(m_hwnd, nullptr, FALSE);
        } catch (...) {}
    }
}

void ColorPickerDialog::UpdateColorFromRgb() {
    if (m_suppressEdit) return;
    auto readComp = [](HWND e) -> int {
        wchar_t buf[16] = {};
        GetWindowTextW(e, buf, 16);
        try { return (std::max)(0, (std::min)(255, std::stoi(buf))); } catch (...) { return 0; }
    };
    int r = readComp(m_editR);
    int g = readComp(m_editG);
    int b = readComp(m_editB);
    m_color = RGB(r, g, b);
    RgbToHsv(m_color, m_h, m_s, m_v);
    m_suppressEdit = true;
    wchar_t hexBuf[16] = {};
    swprintf_s(hexBuf, L"#%02X%02X%02X", r, g, b);
    SetWindowTextW(m_editHex, hexBuf);
    m_suppressEdit = false;
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void ColorPickerDialog::RebuildSvBitmap() {
    if (m_svBmp && std::fabs(m_svHue - m_h) < 0.05) return;
    if (m_svBmp) { DeleteObject(m_svBmp); m_svBmp = nullptr; }
    m_svHue = m_h;

    RECT sv = SvRect();
    int w = sv.right - sv.left;
    int h = sv.bottom - sv.top;
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    DWORD* bits = nullptr;
    HDC screenDC = GetDC(nullptr);
    m_svBmp = CreateDIBSection(screenDC, &bmi, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0);
    ReleaseDC(nullptr, screenDC);
    if (!m_svBmp || !bits) return;

    COLORREF pure = HsvToRgb(m_h, 1.0, 1.0);
    int pr = GetRValue(pure), pg = GetGValue(pure), pb = GetBValue(pure);

    for (int y = 0; y < h; ++y) {
        double val = 1.0 - (double)y / (h - 1);
        for (int x = 0; x < w; ++x) {
            double sat = (double)x / (w - 1);
            int r = (int)std::lround((255.0 * (1.0 - sat) + pr * sat) * val);
            int g = (int)std::lround((255.0 * (1.0 - sat) + pg * sat) * val);
            int b = (int)std::lround((255.0 * (1.0 - sat) + pb * sat) * val);
            bits[y * w + x] = (0xFFu << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
        }
    }
}

// Hue 막대는 색이 바뀌어도 모양이 같으므로 한 번만 만든다 (예전에는 그릴 때마다 펜을 열 몇 백 개씩 만들었다)
void ColorPickerDialog::EnsureHueBitmap() {
    if (m_hueBmp) return;
    RECT hr = HueRect();
    int w = hr.right - hr.left;
    int h = hr.bottom - hr.top;
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    DWORD* bits = nullptr;
    HDC screenDC = GetDC(nullptr);
    m_hueBmp = CreateDIBSection(screenDC, &bmi, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0);
    ReleaseDC(nullptr, screenDC);
    if (!m_hueBmp || !bits) return;
    for (int x = 0; x < w; ++x) {
        COLORREF col = HsvToRgb((double)x / (w - 1) * 360.0, 1.0, 1.0);
        DWORD px = (0xFFu << 24) | ((DWORD)GetRValue(col) << 16) | ((DWORD)GetGValue(col) << 8) | (DWORD)GetBValue(col);
        for (int y = 0; y < h; ++y) bits[y * w + x] = px;
    }
}

void ColorPickerDialog::OnPaintContent(HDC hdc, const RECT& content) {
    const ThemeColors& c = Colors();

    HPEN bPen = CreatePen(PS_SOLID, 1, c.border);
    HPEN oldPen = (HPEN)SelectObject(hdc, bPen);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

    // 세로 구분선 / 왼쪽 구분선
    MoveToEx(hdc, Sc(192), Sc(8), nullptr);
    LineTo(hdc, Sc(192), content.bottom - Sc(8));
    MoveToEx(hdc, Sc(16), Sc(18 + 196), nullptr);
    LineTo(hdc, Sc(176), Sc(18 + 196));

    // 견본 하나를 그리는 도우미 (선택되면 굵은 테두리)
    auto swatch = [&](const RECT& r, HBRUSH fill, bool selected, int penStyle) {
        HPEN p = CreatePen(penStyle, selected ? 2 : 1, selected ? c.textPrimary : c.border);
        HPEN op = (HPEN)SelectObject(hdc, p);
        HBRUSH ob = (HBRUSH)SelectObject(hdc, fill);
        Rectangle(hdc, r.left, r.top, r.right, r.bottom);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(p);
    };

    for (int i = 0; i < 35; ++i) {
        HBRUSH sb = CreateSolidBrush(kPresets[i]);
        swatch(PresetRect(i), sb, kPresets[i] == m_color, PS_SOLID);
        DeleteObject(sb);
    }
    for (int i = 0; i < 5; ++i) {
        if (g_customHas[i]) {
            HBRUSH cb = CreateSolidBrush(g_customColors[i]);
            swatch(CustomRect(i), cb, g_customColors[i] == m_color, PS_SOLID);
            DeleteObject(cb);
        } else {
            HBRUSH cb = CreateSolidBrush(c.bgControl);
            swatch(CustomRect(i), cb, false, PS_DOT);
            DeleteObject(cb);
        }
    }

    // 채도/명도 사각형
    RECT sv = SvRect();
    RebuildSvBitmap();
    if (m_svBmp) {
        HDC svDC = CreateCompatibleDC(hdc);
        HBITMAP oldSv = (HBITMAP)SelectObject(svDC, m_svBmp);
        BitBlt(hdc, sv.left, sv.top, sv.right - sv.left, sv.bottom - sv.top, svDC, 0, 0, SRCCOPY);
        SelectObject(svDC, oldSv);
        DeleteDC(svDC);
    }
    Rectangle(hdc, sv.left, sv.top, sv.right, sv.bottom);

    // 채도/명도 핸들
    int svX = sv.left + (int)std::lround(m_s * (sv.right - sv.left - 1));
    int svY = sv.top + (int)std::lround((1.0 - m_v) * (sv.bottom - sv.top - 1));
    {
        HPEN wPen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        HPEN kPen = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
        HPEN op = (HPEN)SelectObject(hdc, wPen);
        Ellipse(hdc, svX - Sc(6), svY - Sc(6), svX + Sc(7), svY + Sc(7));
        SelectObject(hdc, kPen);
        Ellipse(hdc, svX - Sc(5), svY - Sc(5), svX + Sc(6), svY + Sc(6));
        SelectObject(hdc, op);
        DeleteObject(wPen);
        DeleteObject(kPen);
    }

    // 현재 색 미리보기
    {
        RECT pv = { Sc(208), Sc(182), Sc(232), Sc(206) };
        HBRUSH pb = CreateSolidBrush(m_color);
        HBRUSH ob = (HBRUSH)SelectObject(hdc, pb);
        Rectangle(hdc, pv.left, pv.top, pv.right, pv.bottom);
        SelectObject(hdc, ob);
        DeleteObject(pb);
    }

    // Hue 막대 (캐시된 비트맵)
    RECT hr = HueRect();
    int hw = hr.right - hr.left;
    EnsureHueBitmap();
    if (m_hueBmp) {
        HDC hd = CreateCompatibleDC(hdc);
        HBITMAP oh = (HBITMAP)SelectObject(hd, m_hueBmp);
        BitBlt(hdc, hr.left, hr.top, hw, hr.bottom - hr.top, hd, 0, 0, SRCCOPY);
        SelectObject(hd, oh);
        DeleteDC(hd);
    }
    Rectangle(hdc, hr.left, hr.top, hr.right, hr.bottom);

    int hx = hr.left + (int)std::lround((m_h / 360.0) * (hw - 1));
    int hy = (hr.top + hr.bottom) / 2;
    {
        HBRUSH hb = CreateSolidBrush(HsvToRgb(m_h, 1.0, 1.0));
        HPEN hp = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        HBRUSH ob = (HBRUSH)SelectObject(hdc, hb);
        HPEN op = (HPEN)SelectObject(hdc, hp);
        Ellipse(hdc, hx - Sc(6), hy - Sc(6), hx + Sc(7), hy + Sc(7));
        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        DeleteObject(hb);
        DeleteObject(hp);
    }

    // 입력칸 테두리
    {
        HBRUSH eb = CreateSolidBrush(c.bgControl);
        HPEN hexPen = CreatePen(PS_SOLID, 1, c.textSecondary);
        HBRUSH ob = (HBRUSH)SelectObject(hdc, eb);
        HPEN op = (HPEN)SelectObject(hdc, hexPen);
        Rectangle(hdc, Sc(208), Sc(216), Sc(304), Sc(244));
        SelectObject(hdc, bPen);
        Rectangle(hdc, Sc(312), Sc(216), Sc(360), Sc(244));
        Rectangle(hdc, Sc(366), Sc(216), Sc(414), Sc(244));
        Rectangle(hdc, Sc(420), Sc(216), Sc(472), Sc(244));
        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        DeleteObject(eb);
        DeleteObject(hexPen);
    }

    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(bPen);
}

void ColorPickerDialog::CancelEyedropper() {
    m_eyedropper = false;
    ReleaseCapture();
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
}

bool ColorPickerDialog::OnKey(UINT vk) {
    if (vk == VK_ESCAPE) {
        if (m_eyedropper) { CancelEyedropper(); return true; }
        OnCloseRequested();
        return true;
    }
    if (vk == VK_RETURN) {
        if (m_eyedropper) return true;
        m_isDefault = false;
        EndModal(IDOK);
        return true;
    }
    return false;
}

bool ColorPickerDialog::OnMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) {
    const ThemeColors& c = Colors();
    result = 0;

    switch (msg) {
    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (!dis || dis->CtlType != ODT_BUTTON) return false;

        if (dis->CtlID == IDC_CP_BTN_EYEDROP) {
            DrawFlatButtonBase(dis, Theme(), false, false, false);
            int cx = (dis->rcItem.left + dis->rcItem.right) / 2;
            int cy = (dis->rcItem.top + dis->rcItem.bottom) / 2;
            HPEN ip = CreatePen(PS_SOLID, 1, c.textPrimary);
            HPEN oip = (HPEN)SelectObject(dis->hDC, ip);
            MoveToEx(dis->hDC, cx - Sc(5), cy + Sc(5), nullptr);
            LineTo(dis->hDC, cx + Sc(3), cy - Sc(3));
            MoveToEx(dis->hDC, cx + Sc(1), cy - Sc(5), nullptr);
            LineTo(dis->hDC, cx + Sc(5), cy - Sc(1));
            MoveToEx(dis->hDC, cx + Sc(3), cy - Sc(3), nullptr);
            LineTo(dis->hDC, cx + Sc(5), cy - Sc(5));
            SelectObject(dis->hDC, oip);
            DeleteObject(ip);
            result = TRUE;
            return true;
        }
        if (dis->CtlID == IDC_CP_BTN_DEFAULT) {
            DrawFlatButtonBase(dis, Theme(), false, false, false);   // 배경 + 테두리 (글자는 비어 있음)

            int sy = (dis->rcItem.top + dis->rcItem.bottom) / 2 - Sc(7);
            RECT sw = { dis->rcItem.left + Sc(14), sy, dis->rcItem.left + Sc(28), sy + Sc(14) };
            HBRUSH sb = CreateSolidBrush(c.bgEditor);
            HPEN sp = CreatePen(PS_SOLID, 1, c.textSecondary);
            HBRUSH oldB = (HBRUSH)SelectObject(dis->hDC, sb);
            HPEN oldP = (HPEN)SelectObject(dis->hDC, sp);
            Rectangle(dis->hDC, sw.left, sw.top, sw.right, sw.bottom);
            HPEN rp = CreatePen(PS_SOLID, 1, RGB(220, 60, 60));
            SelectObject(dis->hDC, rp);
            MoveToEx(dis->hDC, sw.left + 1, sw.bottom - 2, nullptr);
            LineTo(dis->hDC, sw.right - 1, sw.top + 1);
            SelectObject(dis->hDC, oldP);
            SelectObject(dis->hDC, oldB);
            DeleteObject(sb); DeleteObject(sp); DeleteObject(rp);

            HFONT of = (HFONT)SelectObject(dis->hDC, FontNormal());
            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, c.textPrimary);
            RECT tr = { dis->rcItem.left + Sc(34), dis->rcItem.top, dis->rcItem.right - Sc(6), dis->rcItem.bottom };
            DrawTextW(dis->hDC, Tr(L"기본값 / 색상 없음"), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dis->hDC, of);
            result = TRUE;
            return true;
        }
        return false;     // 확인/취소/추가 는 기반 클래스의 기본 플랫 버튼
    }

    case WM_LBUTTONDOWN: {
        if (m_eyedropper) {                                   // 화면 아무 곳이나 찍어서 색을 가져온다
            POINT spt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            ClientToScreen(m_hwnd, &spt);
            HDC sdc = GetDC(nullptr);
            COLORREF picked = GetPixel(sdc, spt.x, spt.y);
            ReleaseDC(nullptr, sdc);
            CancelEyedropper();
            if (picked != CLR_INVALID) SetRgb(picked);
            return true;
        }
        POINT pt = ContentPoint(lp);
        for (int i = 0; i < 35; ++i) {
            RECT r = PresetRect(i);
            if (PtInRect(&r, pt)) { SetRgb(kPresets[i]); return true; }
        }
        for (int i = 0; i < 5; ++i) {
            RECT r = CustomRect(i);
            if (g_customHas[i] && PtInRect(&r, pt)) { SetRgb(g_customColors[i]); return true; }
        }
        RECT sv = SvRect();
        if (PtInRect(&sv, pt)) {
            m_dragSv = true;
            SetCapture(m_hwnd);
            double s = (double)(pt.x - sv.left) / (sv.right - sv.left - 1);
            double v = 1.0 - (double)(pt.y - sv.top) / (sv.bottom - sv.top - 1);
            SetHsv(m_h, s, v);
            return true;
        }
        RECT hr = HueRect();
        int slack = Sc(4);
        if (pt.x >= hr.left && pt.x <= hr.right && pt.y >= hr.top - slack && pt.y <= hr.bottom + slack) {
            m_dragHue = true;
            SetCapture(m_hwnd);
            double h = (double)(pt.x - hr.left) / (hr.right - hr.left - 1) * 360.0;
            SetHsv(h, m_s, m_v);
            return true;
        }
        return true;
    }

    case WM_MOUSEMOVE: {
        POINT pt = ContentPoint(lp);
        if (m_dragSv) {
            RECT sv = SvRect();
            int cx = (std::max)((int)sv.left, (std::min)((int)sv.right - 1, (int)pt.x));
            int cy = (std::max)((int)sv.top, (std::min)((int)sv.bottom - 1, (int)pt.y));
            double s = (double)(cx - sv.left) / (sv.right - sv.left - 1);
            double v = 1.0 - (double)(cy - sv.top) / (sv.bottom - sv.top - 1);
            SetHsv(m_h, s, v);
            return true;
        }
        if (m_dragHue) {
            RECT hr = HueRect();
            int cx = (std::max)((int)hr.left, (std::min)((int)hr.right - 1, (int)pt.x));
            double h = (double)(cx - hr.left) / (hr.right - hr.left - 1) * 360.0;
            SetHsv(h, m_s, m_v);
            return true;
        }
        return false;
    }

    case WM_LBUTTONUP:
        if (m_dragSv || m_dragHue) {
            m_dragSv = false;
            m_dragHue = false;
            ReleaseCapture();
            return true;
        }
        return false;

    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (code == EN_CHANGE) {
            if (id == IDC_CP_HEX) UpdateColorFromHex();
            else if (id == IDC_CP_R || id == IDC_CP_G || id == IDC_CP_B) UpdateColorFromRgb();
            return true;
        }
        if (id == IDC_CP_BTN_DEFAULT) { m_isDefault = true; EndModal(IDOK); return true; }
        if (id == IDC_CP_BTN_EYEDROP) {
            m_eyedropper = true;
            SetCapture(m_hwnd);
            SetCursor(LoadCursorW(nullptr, IDC_CROSS));
            return true;
        }
        if (id == IDC_CP_BTN_ADDCUSTOM) {
            g_customColors[g_customNext] = m_color;
            g_customHas[g_customNext] = true;
            g_customNext = (g_customNext + 1) % 5;
            InvalidateRect(m_hwnd, nullptr, FALSE);
            return true;
        }
        if (id == IDC_CP_BTN_OK) { m_isDefault = false; EndModal(IDOK); return true; }
        if (id == IDC_CP_BTN_CANCEL) { EndModal(IDCANCEL); return true; }
        return false;
    }
    }
    return false;
}
