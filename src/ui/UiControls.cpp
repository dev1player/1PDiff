#include "UiControls.h"

void UiDrawCheckBox(const DRAWITEMSTRUCT* dis, AppTheme theme, bool checked, COLORREF bg) {
    if (!dis) return;
    const ThemeColors& c = GetThemeColors(theme);
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;

    HBRUSH bgBr = CreateSolidBrush(bg);
    FillRect(hdc, &rc, bgBr);
    DeleteObject(bgBr);

    const int sz = Sc(15);
    int by = (rc.top + rc.bottom - sz) / 2;
    RECT box = { rc.left + 1, by, rc.left + 1 + sz, by + sz };
    COLORREF fillCol = checked ? c.accent : c.bgControl;
    COLORREF borderCol = checked ? c.accent : c.border;
    HBRUSH boxBr = CreateSolidBrush(fillCol);
    HPEN boxPen = CreatePen(PS_SOLID, 1, borderCol);
    HBRUSH oldB = (HBRUSH)SelectObject(hdc, boxBr);
    HPEN oldP = (HPEN)SelectObject(hdc, boxPen);
    RoundRect(hdc, box.left, box.top, box.right, box.bottom, Sc(3), Sc(3));
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(boxBr);
    DeleteObject(boxPen);

    if (checked) {
        HPEN chkPen = CreatePen(PS_SOLID, (std::max)(2, Sc(2)), RGB(255, 255, 255));
        HPEN oldCP = (HPEN)SelectObject(hdc, chkPen);
        MoveToEx(hdc, box.left + Sc(3), box.top + Sc(7), nullptr);
        LineTo(hdc, box.left + Sc(6), box.top + Sc(10));
        LineTo(hdc, box.left + Sc(11), box.top + Sc(4));
        SelectObject(hdc, oldCP);
        DeleteObject(chkPen);
    }

    wchar_t text[128] = {};
    GetWindowTextW(dis->hwndItem, text, 128);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, c.textPrimary);
    RECT textRc = { box.right + Sc(7), rc.top, rc.right, rc.bottom };
    DrawTextW(hdc, text, -1, &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}
