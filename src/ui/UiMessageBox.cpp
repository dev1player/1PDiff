#include "UiMessageBox.h"
#include "UiI18n.h"
#include "UiDialog.h"
#include <algorithm>

namespace {

class MessageBoxDialog : public UiDialog {
public:

    int Show(HWND parent, const wchar_t* text, const wchar_t* caption, UINT type, AppTheme theme) {
        m_text = text ? text : L"";
        m_btnType = (type & MB_TYPEMASK);
        SetTitle(caption ? caption : L"");
        SetTheme(theme);

        // 기본 버튼 / 취소 버튼 결정
        UINT def = (type & MB_DEFMASK);
        if (m_btnType == MB_YESNOCANCEL) {
            m_cancelId = IDCANCEL;
            m_defaultId = (def == MB_DEFBUTTON2) ? IDNO : (def == MB_DEFBUTTON3 ? IDCANCEL : IDYES);
        } else if (m_btnType == MB_YESNO) {
            m_cancelId = IDNO;
            m_defaultId = (def == MB_DEFBUTTON2) ? IDNO : IDYES;
        } else {
            m_cancelId = IDOK;
            m_defaultId = IDOK;
        }
        return RunModal(parent);
    }

protected:
    void OnPrepare() override {
        m_padX = Sc(20);
        m_footerH = Sc(50);
        const int contentW = Sc(340);

        HDC dc = GetDC(nullptr);
        HFONT old = (HFONT)SelectObject(dc, FontNormal());
        RECT calc = { 0, 0, contentW - m_padX * 2, 0 };
        DrawTextW(dc, m_text.c_str(), -1, &calc, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
        SelectObject(dc, old);
        ReleaseDC(nullptr, dc);

        int textH = (std::max)(Sc(24), (int)(calc.bottom - calc.top));
        SetContentSize(contentW, Sc(18) + textH + Sc(18) + m_footerH);
    }

    void OnCreateControls() override {
        RECT rc = {};
        GetClientRect(m_hwnd, &rc);
        const int w = rc.right;
        const int contentH = rc.bottom;
        const int btnW = Sc(76), btnH = Sc(28), gap = Sc(8);
        const int btnY = contentH - m_footerH + (m_footerH - btnH) / 2;

        if (m_btnType == MB_YESNOCANCEL) {
            int cX = w - Sc(16) - btnW;
            int nX = cX - gap - btnW;
            int yX = nX - gap - btnW;
            AddButton(IDYES, Tr(L"예"), yX, btnY, btnW, btnH);
            AddButton(IDNO, Tr(L"아니오"), nX, btnY, btnW, btnH);
            AddButton(IDCANCEL, Tr(L"취소"), cX, btnY, btnW, btnH);
        } else if (m_btnType == MB_YESNO) {
            int nX = w - Sc(16) - btnW;
            int yX = nX - gap - btnW;
            AddButton(IDYES, Tr(L"예"), yX, btnY, btnW, btnH);
            AddButton(IDNO, Tr(L"아니오"), nX, btnY, btnW, btnH);
        } else {
            AddButton(IDOK, Tr(L"확인"), w - Sc(16) - btnW, btnY, btnW, btnH);
        }
    }

    void OnPaintContent(HDC hdc, const RECT& content) override {
        SetTextColor(hdc, Colors().textPrimary);
        RECT tr = { m_padX, Sc(18), content.right - m_padX, content.bottom - m_footerH - Sc(10) };
        DrawTextW(hdc, m_text.c_str(), -1, &tr, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
    }

    bool OnMessage(UINT msg, WPARAM wp, LPARAM, LRESULT& result) override {
        if (msg == WM_COMMAND) {
            int id = LOWORD(wp);
            if (id == IDOK || id == IDYES || id == IDNO || id == IDCANCEL) {
                EndModal(id);
                result = 0;
                return true;
            }
        }
        return false;
    }

    bool OnKey(UINT vk) override {
        const bool hasYesNo = (m_btnType == MB_YESNO || m_btnType == MB_YESNOCANCEL);
        if (vk == VK_RETURN) { EndModal(m_defaultId); return true; }
        if (vk == VK_ESCAPE) { EndModal(m_cancelId); return true; }
        if (hasYesNo && (vk == 'Y')) { EndModal(IDYES); return true; }
        if (hasYesNo && (vk == 'N')) { EndModal(IDNO); return true; }
        return false;
    }

    void OnCloseRequested() override { EndModal(m_cancelId); }
    bool IsPrimaryButton(int id) const override { return id == m_defaultId; }

private:
    std::wstring m_text;
    UINT m_btnType = MB_OK;
    int m_defaultId = IDOK;
    int m_cancelId = IDOK;
    int m_padX = 0;
    int m_footerH = 0;
};

} // namespace

int UiMessageBox(HWND parent, const wchar_t* text, const wchar_t* caption, UINT type, AppTheme theme) {
    MessageBoxDialog dlg;
    return dlg.Show(parent, text, caption, type, theme);
}
