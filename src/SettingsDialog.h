#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <vector>
#include "Settings.h"
#include "ui/UiDialog.h"
#include "ui/UiFlatControls.h"
#include "ui/UiShortcutGrid.h"

class SettingsDialog : public UiDialog {
public:
    bool ShowModal(HWND hParent, HINSTANCE hInst, AppSettings& inOutSettings);

protected:
    void OnCreateControls() override;
    void OnPaintContent(HDC hdc, const RECT& content) override;
    bool OnMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) override;
    bool OnKey(UINT vk) override;
    void OnThemeChanged() override;
    void OnDestroyResources() override;
    bool IsPrimaryButton(int id) const override;

private:
    void SwitchTab(int tabIndex); // 0 = 일반, 1 = 외형, 2 = 단축키, 3 = 사이드패널
    void RebuildShortcutRows();
    bool* CheckFlagFor(int id);
    void RebuildContentBrush();
    // 언어 전환 지원: 텍스트를 가진 컨트롤을 (HWND, 한국어 원문)으로 등록해 두고, 언어가 바뀌면 다시 설정한다
    HWND Txt(HWND h, const wchar_t* ko);
    void ApplyTexts();
    void PickDiffColor(int kind); // 0 = Added, 1 = Deleted, 2 = Modified

    HBRUSH m_contentBrush = nullptr;

    // 왼쪽 세로 탭 (일반 / 외형 / 단축키 / 사이드패널)
    HWND m_btnTabGeneral = nullptr;
    HWND m_btnTabAppearance = nullptr;
    HWND m_btnTabShortcuts = nullptr;
    HWND m_btnTabSidePanel = nullptr;
    int m_activeTab = 0;

    // 0: 일반 (글꼴 / 기타 / 언어)
    HWND m_lblSectionFont = nullptr;
    FlatComboBox m_cmbFont;
    FlatComboBox m_cmbSize;
    HWND m_lblSectionOther = nullptr;
    HWND m_chkLineNumbers = nullptr;
    HWND m_chkSyncScroll = nullptr;
    HWND m_lblSectionLang = nullptr;
    HWND m_btnLangKo = nullptr;     // 라디오 버튼처럼 하나만 선택되는 언어 버튼 2개
    HWND m_btnLangEn = nullptr;
    std::vector<std::pair<HWND, const wchar_t*>> m_texts;

    // 1: 외형 (테마 / 비교 강조)
    HWND m_lblSectionTheme = nullptr;
    HWND m_radThemeSystem = nullptr;
    HWND m_radThemeLight = nullptr;
    HWND m_radThemeDark = nullptr;
    HWND m_lblSectionDiffHighlight = nullptr;
    HWND m_btnColAdded = nullptr;
    HWND m_btnColDeleted = nullptr;
    HWND m_btnColModified = nullptr;
    HWND m_btnColReset = nullptr;

    // 2: 단축키
    UiShortcutGrid m_grid;
    std::vector<UiShortcutRow> m_rows;

    // 3: 사이드패널
    HWND m_lblSectionListPanel = nullptr;
    HWND m_chkOnlyDiff = nullptr;
    HWND m_chkShowDeleted = nullptr;
    HWND m_chkShowAdded = nullptr;
    HWND m_chkFileNameOnly = nullptr;
    HWND m_chkSubfolders = nullptr;
    HWND m_chkIgnoreCase = nullptr;
    HWND m_chkIgnoreWs = nullptr;

    // 하단 버튼
    HWND m_btnReset = nullptr;

    AppSettings m_working;
};
