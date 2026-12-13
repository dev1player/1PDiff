#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include "ui/UiDialog.h"

class NewCompareDialog : public UiDialog {
public:
    bool ShowModal(HWND hParent, AppTheme theme, std::wstring& inOutLeftPath, std::wstring& inOutRightPath);

protected:
    void OnCreateControls() override;
    void OnPaintContent(HDC hdc, const RECT& content) override;
    bool OnMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) override;
    bool OnKey(UINT vk) override;
    bool IsPrimaryButton(int id) const override;

private:
    static LRESULT CALLBACK DropEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void BrowseTarget(HWND targetEdit, HWND anchorBtn);

    HWND m_editLeft = nullptr;
    HWND m_btnBrowseLeft = nullptr;
    HWND m_editRight = nullptr;
    HWND m_btnBrowseRight = nullptr;
    std::wstring m_leftPath;
    std::wstring m_rightPath;
};
