#include "NewCompareDialog.h"
#include "ui/UiI18n.h"
#include "MainWindowInternal.h"
#include <shellapi.h>

enum {
    IDC_NC_EDIT_LEFT = 6001,
    IDC_NC_BTN_LEFT = 6002,
    IDC_NC_EDIT_RIGHT = 6003,
    IDC_NC_BTN_RIGHT = 6004,
    IDC_NC_BTN_OK = 6005,
    IDC_NC_BTN_CANCEL = 6006
};

static const int kLogicalW = 540;
static const int kLogicalH = 228;

LRESULT CALLBACK NewCompareDialog::DropEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    WNDPROC orig = reinterpret_cast<WNDPROC>(GetPropW(hwnd, L"OPD_ORIG_PROC"));
    if (msg == WM_DROPFILES) {
        HDROP hDrop = reinterpret_cast<HDROP>(wp);
        wchar_t path[MAX_PATH] = {};
        if (DragQueryFileW(hDrop, 0, path, MAX_PATH) > 0) {
            SetWindowTextW(hwnd, path);
        }
        DragFinish(hDrop);
        return 0;
    }
    if (msg == WM_NCDESTROY) {
        RemovePropW(hwnd, L"OPD_ORIG_PROC");
        if (orig) SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(orig));
    }
    return orig ? CallWindowProcW(orig, hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

bool NewCompareDialog::ShowModal(HWND hParent, AppTheme theme, std::wstring& inOutLeftPath, std::wstring& inOutRightPath) {
    m_leftPath = inOutLeftPath;
    m_rightPath = inOutRightPath;
    SetTitle(Tr(L"새 작업 - 비교 경로 지정"));
    SetTheme(theme);
    SetContentSize(Sc(kLogicalW), Sc(kLogicalH));
    int r = RunModal(hParent);
    if (r == IDOK) {
        inOutLeftPath = m_leftPath;
        inOutRightPath = m_rightPath;
        return true;
    }
    return false;
}

bool NewCompareDialog::IsPrimaryButton(int id) const { return id == IDC_NC_BTN_OK; }

void NewCompareDialog::OnCreateControls() {
    AddChild(L"STATIC", Tr(L"왼쪽 비교 경로  —  파일 / 폴더 / ZIP (드래그 가능)"), 0,
        Sc(18), Sc(18), Sc(500), Sc(20), 0, FontBold());
    m_editLeft = AddEdit(IDC_NC_EDIT_LEFT, Sc(22), Sc(46), Sc(456), Sc(22), FontNormal());
    DragAcceptFiles(m_editLeft, TRUE);
    SetPropW(m_editLeft, L"OPD_ORIG_PROC", reinterpret_cast<HANDLE>(
        SetWindowLongPtrW(m_editLeft, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(DropEditProc))));
    SetWindowTextW(m_editLeft, m_leftPath.c_str());
    m_btnBrowseLeft = AddButton(IDC_NC_BTN_LEFT, L"", Sc(488), Sc(42), Sc(34), Sc(28));

    AddChild(L"STATIC", Tr(L"오른쪽 비교 경로  —  파일 / 폴더 / ZIP (드래그 가능)"), 0,
        Sc(18), Sc(90), Sc(500), Sc(20), 0, FontBold());
    m_editRight = AddEdit(IDC_NC_EDIT_RIGHT, Sc(22), Sc(118), Sc(456), Sc(22), FontNormal());
    DragAcceptFiles(m_editRight, TRUE);
    SetPropW(m_editRight, L"OPD_ORIG_PROC", reinterpret_cast<HANDLE>(
        SetWindowLongPtrW(m_editRight, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(DropEditProc))));
    SetWindowTextW(m_editRight, m_rightPath.c_str());
    m_btnBrowseRight = AddButton(IDC_NC_BTN_RIGHT, L"", Sc(488), Sc(114), Sc(34), Sc(28));

    int btnY = Sc(kLogicalH) - Sc(40);
    int cancelX = Sc(kLogicalW) - Sc(18) - Sc(86);
    int okX = cancelX - Sc(8) - Sc(96);
    AddButton(IDC_NC_BTN_OK,     Tr(L"비교 시작"), okX,     btnY, Sc(96), Sc(30));
    AddButton(IDC_NC_BTN_CANCEL, Tr(L"취소"),      cancelX, btnY, Sc(86), Sc(30));
}

void NewCompareDialog::OnPaintContent(HDC hdc, const RECT& content) {
    const ThemeColors& c = Colors();
    HPEN pen = CreatePen(PS_SOLID, 1, c.border);
    HPEN oldP = (HPEN)SelectObject(hdc, pen);
    HBRUSH eb = CreateSolidBrush(c.bgControl);
    HBRUSH oldB = (HBRUSH)SelectObject(hdc, eb);

    Rectangle(hdc, Sc(18), Sc(42), Sc(482), Sc(70));
    Rectangle(hdc, Sc(18), Sc(114), Sc(482), Sc(142));

    int footerY = content.bottom - Sc(52);
    MoveToEx(hdc, 0, footerY, nullptr);
    LineTo(hdc, content.right, footerY);

    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(eb);
    DeleteObject(pen);
}

void NewCompareDialog::BrowseTarget(HWND targetEdit, HWND) {
    std::wstring chosen;
    if (BrowseFileOrFolderDialog(m_hwnd, chosen)) {
        SetWindowTextW(targetEdit, chosen.c_str());
    }
}

bool NewCompareDialog::OnKey(UINT vk) {
    if (vk == VK_RETURN) {
        SendMessageW(m_hwnd, WM_COMMAND, IDC_NC_BTN_OK, 0);
        return true;
    }
    return UiDialog::OnKey(vk);
}

bool NewCompareDialog::OnMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) {
    result = 0;
    if (msg == WM_DRAWITEM) {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (dis && dis->CtlType == ODT_BUTTON &&
            (dis->CtlID == IDC_NC_BTN_LEFT || dis->CtlID == IDC_NC_BTN_RIGHT)) {
            DrawFlatButtonBase(dis, Theme(), false, false, false);
            DrawFolderGdiIcon(dis->hDC, dis->rcItem, Colors().textPrimary);
            result = TRUE;
            return true;
        }
    }
    if (msg == WM_CTLCOLORSTATIC) {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, Colors().textPrimary);
        SetBkColor(hdc, Colors().bgPanel);
        return false;
    }
    if (msg == WM_COMMAND) {
        int id = LOWORD(wp);
        if (id == IDC_NC_BTN_LEFT)  { BrowseTarget(m_editLeft, m_btnBrowseLeft); return true; }
        if (id == IDC_NC_BTN_RIGHT) { BrowseTarget(m_editRight, m_btnBrowseRight); return true; }
        if (id == IDC_NC_BTN_OK) {
            auto readE = [](HWND h) {
                int len = GetWindowTextLengthW(h);
                std::wstring s(len, 0);
                if (len > 0) GetWindowTextW(h, &s[0], len + 1);
                return s;
            };
            m_leftPath = readE(m_editLeft);
            m_rightPath = readE(m_editRight);
            EndModal(IDOK);
            return true;
        }
        if (id == IDC_NC_BTN_CANCEL) {
            EndModal(IDCANCEL);
            return true;
        }
    }
    return false;
}
