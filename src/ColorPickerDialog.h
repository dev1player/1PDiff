#pragma once
// 색상 선택 대화상자 (UiDialog 기반). 앱 코드에 의존하지 않고 ui/ 계층만 사용한다.
#include <windows.h>
#include "ui/UiDialog.h"

class ColorPickerDialog : public UiDialog {
public:
    struct Result {
        bool accepted = false;
        bool isDefaultOrNone = false;
        COLORREF color = RGB(0, 0, 0);
    };


    // hInst 는 이전 시그니처 호환용 (사용하지 않음)
    Result ShowModal(HWND hParent, HINSTANCE hInst, AppTheme theme, COLORREF initialColor, bool isBackColor);

protected:
    void OnCreateControls() override;
    void OnPaintContent(HDC hdc, const RECT& content) override;
    bool OnMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) override;
    bool OnKey(UINT vk) override;
    void OnDestroyResources() override;
    bool IsPrimaryButton(int id) const override;

private:
    void RebuildSvBitmap();
    void EnsureHueBitmap();
    void UpdateInputsFromColor();
    void UpdateColorFromHex();
    void UpdateColorFromRgb();
    void SetRgb(COLORREF col, bool updateInputs = true);
    void SetHsv(double h, double s, double v, bool updateInputs = true);
    void CancelEyedropper();

    bool m_isBackColor = false;

    HWND m_editHex = nullptr;
    HWND m_editR = nullptr;
    HWND m_editG = nullptr;
    HWND m_editB = nullptr;

    HBITMAP m_svBmp = nullptr;      // 현재 색상(Hue)의 채도/명도 사각형 (Hue 가 바뀔 때만 다시 만든다)
    double m_svHue = -1.0;
    HBITMAP m_hueBmp = nullptr;     // Hue 막대 (한 번만 만들어 재사용)

    double m_h = 224.0; // 0..360
    double m_s = 0.82;  // 0..1
    double m_v = 0.69;  // 0..1
    COLORREF m_color = RGB(30, 64, 175);

    bool m_dragSv = false;
    bool m_dragHue = false;
    bool m_eyedropper = false;
    bool m_suppressEdit = false;
    bool m_isDefault = false;
};
