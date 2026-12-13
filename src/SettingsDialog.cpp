#include "SettingsDialog.h"
#include "ColorPickerDialog.h"
#include "ui/UiControls.h"
#include <windowsx.h>
#include <algorithm>
#include <cstdio>

enum {
    IDC_SET_TAB_GENERAL = 4001,
    IDC_SET_TAB_APPEARANCE = 4002,
    IDC_SET_TAB_SHORTCUTS = 4003,
    IDC_SET_TAB_SIDEPANEL = 4004,

    IDC_SET_CMB_FONT = 4010,
    IDC_SET_CMB_SIZE = 4011,
    IDC_SET_CHK_LINENUM = 4012,
    IDC_SET_CHK_SYNCSCROLL = 4013,
    IDC_SET_BTN_LANG_KO = 4014,
    IDC_SET_BTN_LANG_EN = 4015,

    IDC_SET_RAD_THEME_SYSTEM = 4020,
    IDC_SET_RAD_THEME_LIGHT = 4021,
    IDC_SET_RAD_THEME_DARK = 4022,
    IDC_SET_BTN_COL_ADDED = 4023,
    IDC_SET_BTN_COL_DELETED = 4024,
    IDC_SET_BTN_COL_MODIFIED = 4025,
    IDC_SET_BTN_COL_RESET = 4026,

    IDC_SET_CHK_ONLYDIFF = 4030,
    IDC_SET_CHK_SHOWDELETED = 4031,
    IDC_SET_CHK_SHOWADDED = 4032,
    IDC_SET_CHK_FILENAMEONLY = 4033,
    IDC_SET_CHK_SUBFOLDERS = 4034,
    IDC_SET_CHK_IGNORECASE = 4035,
    IDC_SET_CHK_IGNOREWS = 4036,

    IDC_SET_BTN_RESET = 4040,
    IDC_SET_BTN_SAVE = 4041,
    IDC_SET_BTN_CANCEL = 4042
};

static const int kLogicalW = 612;
static const int kLogicalH = 440;
static const int kSideW = 134;
static const int kFooterH = 52;

bool SettingsDialog::ShowModal(HWND hParent, HINSTANCE, AppSettings& inOutSettings) {
    m_working = inOutSettings;
    m_activeTab = 0;
    m_texts.clear();
    RebuildShortcutRows();

    SetTitle(Tr(L"설정"));
    SetTheme(m_working.theme);
    SetContentSize(Sc(kLogicalW), Sc(kLogicalH));
    int r = RunModal(hParent);

    if (r == IDOK) {
        for (size_t i = 0; i < m_rows.size() && i < m_working.shortcuts.size(); ++i) {
            m_working.shortcuts[i].key1 = m_rows[i].key1;
            m_working.shortcuts[i].key2 = m_rows[i].key2;
        }
        inOutSettings = m_working;
        return true;
    }
    UiSetLanguage(inOutSettings.language);   // 취소: 미리보기로 바꿨던 언어를 되돌린다
    return false;
}

void SettingsDialog::RebuildShortcutRows() {
    m_rows.clear();
    for (const auto& sc : m_working.shortcuts) {
        UiShortcutRow row;
        row.name = TrDyn(sc.name);        // 단축키 이름은 한국어 원문으로 저장되어 있고, 표시할 때 번역한다
        row.key1 = sc.key1;
        row.key2 = sc.key2;
        m_rows.push_back(row);
    }
}

bool SettingsDialog::IsPrimaryButton(int id) const { return id == IDC_SET_BTN_SAVE; }

HWND SettingsDialog::Txt(HWND h, const wchar_t* ko) {
    if (h) {
        m_texts.emplace_back(h, ko);
        SetWindowTextW(h, Tr(ko));
    }
    return h;
}

void SettingsDialog::ApplyTexts() {
    for (const auto& x : m_texts) SetWindowTextW(x.first, Tr(x.second));
    if (m_hwnd) SetWindowTextW(m_hwnd, Tr(L"설정"));
    for (size_t i = 0; i < m_rows.size() && i < m_working.shortcuts.size(); ++i)
        m_rows[i].name = TrDyn(m_working.shortcuts[i].name);
    m_grid.Refresh();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, TRUE);
}

void SettingsDialog::RebuildContentBrush() {
    if (m_contentBrush) DeleteObject(m_contentBrush);
    m_contentBrush = CreateSolidBrush(Colors().bgEditor);
}

void SettingsDialog::OnDestroyResources() {
    if (m_contentBrush) { DeleteObject(m_contentBrush); m_contentBrush = nullptr; }
}

void SettingsDialog::OnCreateControls() {
    HINSTANCE hInst = GetModuleHandleW(nullptr);

    // 왼쪽 세로 탭: 일반 / 외형 / 단축키 / 사이드패널
    m_btnTabGeneral = Txt(AddButton(IDC_SET_TAB_GENERAL, L"",       Sc(12), Sc(16),  Sc(110), Sc(34)), L"일반");
    m_btnTabAppearance = Txt(AddButton(IDC_SET_TAB_APPEARANCE, L"",       Sc(12), Sc(56),  Sc(110), Sc(34)), L"외형");
    m_btnTabShortcuts = Txt(AddButton(IDC_SET_TAB_SHORTCUTS, L"",     Sc(12), Sc(96),  Sc(110), Sc(34)), L"단축키");
    m_btnTabSidePanel = Txt(AddButton(IDC_SET_TAB_SIDEPANEL, L"", Sc(12), Sc(136), Sc(110), Sc(34)), L"사이드패널");

    auto label = [&](const wchar_t* ko, int y) {
        return Txt(AddChild(L"STATIC", L"", 0, Sc(152), Sc(y), Sc(440), Sc(20), 0, FontBold()), ko);
    };
    auto check = [&](const wchar_t* ko, int id, int y, int w) {
        return Txt(AddChild(L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, Sc(152), Sc(y), Sc(w), Sc(22), id, FontNormal()), ko);
    };

    // --- 0: 일반 (글꼴 / 기타 / 언어) ---
    m_lblSectionFont = label(L"글꼴", 20);
    m_cmbFont.Create(m_hwnd, hInst, IDC_SET_CMB_FONT, Sc(152), Sc(54), Sc(240), Sc(28), FontNormal());
    const wchar_t* fonts[] = { L"D2Coding", L"Consolas", L"맑은 고딕", L"돋움", L"바탕", L"Segoe UI", L"Arial" };
    for (const auto* f : fonts) m_cmbFont.AddItem(f);
    m_cmbFont.SelectByText(m_working.defaultFontName);
    m_cmbFont.onSelectionChanged = [this](int, const std::wstring& text) { m_working.defaultFontName = text; };

    m_cmbSize.Create(m_hwnd, hInst, IDC_SET_CMB_SIZE, Sc(404), Sc(54), Sc(96), Sc(28), FontNormal());
    const int sizes[] = { 8, 9, 10, 11, 12, 14, 16, 18, 20, 24 };
    for (int s : sizes) m_cmbSize.AddItem(std::to_wstring(s));
    m_cmbSize.SelectByText(std::to_wstring(m_working.defaultFontSize));
    m_cmbSize.onSelectionChanged = [this](int, const std::wstring& text) {
        try { m_working.defaultFontSize = std::stoi(text); } catch (...) {}
    };

    m_lblSectionOther = label(L"기타", 102);
    m_chkLineNumbers = check(L"줄 번호 표시",     IDC_SET_CHK_LINENUM,    138, 240);
    m_chkSyncScroll  = check(L"좌우 동시 스크롤", IDC_SET_CHK_SYNCSCROLL, 166, 240);

    m_lblSectionLang = label(L"언어", 210);
    // 라디오 버튼처럼 하나만 선택되는 두 버튼 (표시 이름은 각 언어의 자국어 표기라 번역하지 않는다)
    m_btnLangKo = AddButton(IDC_SET_BTN_LANG_KO, L"한국어",  Sc(152), Sc(244), Sc(110), Sc(30));
    m_btnLangEn = AddButton(IDC_SET_BTN_LANG_EN, L"English", Sc(272), Sc(244), Sc(110), Sc(30));

    // --- 1: 외형 (테마 / 비교 강조) ---
    m_lblSectionTheme = label(L"테마", 20);
    m_radThemeSystem = Txt(AddChild(L"BUTTON", L"", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP,
        Sc(152), Sc(56), Sc(125), Sc(22), IDC_SET_RAD_THEME_SYSTEM, FontNormal()), L"윈도우 기본");
    m_radThemeLight = Txt(AddChild(L"BUTTON", L"", BS_AUTORADIOBUTTON,
        Sc(287), Sc(56), Sc(90), Sc(22), IDC_SET_RAD_THEME_LIGHT, FontNormal()), L"라이트");
    m_radThemeDark = Txt(AddChild(L"BUTTON", L"", BS_AUTORADIOBUTTON,
        Sc(387), Sc(56), Sc(90), Sc(22), IDC_SET_RAD_THEME_DARK, FontNormal()), L"다크");
    SendMessageW(m_radThemeSystem, BM_SETCHECK, m_working.theme == AppTheme::System ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(m_radThemeLight,  BM_SETCHECK, m_working.theme == AppTheme::Light  ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(m_radThemeDark,   BM_SETCHECK, m_working.theme == AppTheme::Dark   ? BST_CHECKED : BST_UNCHECKED, 0);

    m_lblSectionDiffHighlight = label(L"비교 강조", 102);
    m_btnColAdded    = AddButton(IDC_SET_BTN_COL_ADDED,    L"", Sc(152), Sc(138), Sc(141), Sc(32));
    m_btnColDeleted  = AddButton(IDC_SET_BTN_COL_DELETED,  L"", Sc(301), Sc(138), Sc(141), Sc(32));
    m_btnColModified = AddButton(IDC_SET_BTN_COL_MODIFIED, L"", Sc(450), Sc(138), Sc(142), Sc(32));
    m_btnColReset = Txt(AddButton(IDC_SET_BTN_COL_RESET, L"", Sc(152), Sc(180), Sc(120), Sc(28)), L"기본 색상 복원");

    // --- 2: 단축키 ---
    m_grid.Create(m_hwnd, Sc(148), Sc(16), Sc(450), Sc(356), FontNormal());
    m_grid.SetRows(&m_rows);

    // --- 3: 사이드패널 ---
    m_lblSectionListPanel = label(L"리스트 패널", 20);
    m_chkOnlyDiff     = check(L"차이 있는 파일만 표시", IDC_SET_CHK_ONLYDIFF,     56,  240);
    m_chkShowDeleted  = check(L"삭제된 파일 표시",      IDC_SET_CHK_SHOWDELETED,  84,  240);
    m_chkShowAdded    = check(L"추가된 파일 표시",      IDC_SET_CHK_SHOWADDED,    112, 240);
    m_chkFileNameOnly = check(L"파일명으로만 비교",     IDC_SET_CHK_FILENAMEONLY, 140, 240);
    m_chkSubfolders   = check(L"하위 폴더 포함 비교",   IDC_SET_CHK_SUBFOLDERS,   168, 240);
    m_chkIgnoreCase   = check(L"대소문자 구분 안 함",   IDC_SET_CHK_IGNORECASE,   196, 240);
    m_chkIgnoreWs     = check(L"공백 무시 비교",        IDC_SET_CHK_IGNOREWS,     224, 240);

    // --- 하단 버튼 ---
    const int footerY = Sc(kLogicalH) - Sc(kFooterH);
    const int btnY = footerY + Sc(11);
    const int cancelX = Sc(kLogicalW) - Sc(16) - Sc(84);
    const int saveX = cancelX - Sc(8) - Sc(84);
    m_btnReset = Txt(AddButton(IDC_SET_BTN_RESET, L"", Sc(16), btnY, Sc(84), Sc(30)), L"초기화");
    Txt(AddButton(IDC_SET_BTN_SAVE, L"", saveX,   btnY, Sc(84), Sc(30)), L"확인");
    Txt(AddButton(IDC_SET_BTN_CANCEL, L"", cancelX, btnY, Sc(84), Sc(30)), L"취소");

    RebuildContentBrush();
    OnThemeChanged();
    SwitchTab(0);
}

void SettingsDialog::OnThemeChanged() {
    RebuildContentBrush();
    m_cmbFont.SetTheme(Theme());
    m_cmbSize.SetTheme(Theme());
    m_grid.SetTheme(Theme());
}

void SettingsDialog::SwitchTab(int tabIndex) {
    m_activeTab = tabIndex;

    int showGen = (tabIndex == 0) ? SW_SHOW : SW_HIDE;
    int showApp = (tabIndex == 1) ? SW_SHOW : SW_HIDE;
    int showSp  = (tabIndex == 3) ? SW_SHOW : SW_HIDE;

    ShowWindow(m_lblSectionFont, showGen);
    m_cmbFont.SetVisible(tabIndex == 0);
    m_cmbSize.SetVisible(tabIndex == 0);
    ShowWindow(m_lblSectionOther, showGen);
    ShowWindow(m_chkLineNumbers, showGen);
    ShowWindow(m_chkSyncScroll, showGen);
    ShowWindow(m_lblSectionLang, showGen);
    ShowWindow(m_btnLangKo, showGen);
    ShowWindow(m_btnLangEn, showGen);

    ShowWindow(m_lblSectionTheme, showApp);
    ShowWindow(m_radThemeSystem, showApp);
    ShowWindow(m_radThemeLight, showApp);
    ShowWindow(m_radThemeDark, showApp);
    ShowWindow(m_lblSectionDiffHighlight, showApp);
    ShowWindow(m_btnColAdded, showApp);
    ShowWindow(m_btnColDeleted, showApp);
    ShowWindow(m_btnColModified, showApp);
    ShowWindow(m_btnColReset, showApp);

    m_grid.SetVisible(tabIndex == 2);
    ShowWindow(m_btnReset, tabIndex == 2 ? SW_SHOW : SW_HIDE);

    ShowWindow(m_lblSectionListPanel, showSp);
    ShowWindow(m_chkOnlyDiff, showSp);
    ShowWindow(m_chkShowDeleted, showSp);
    ShowWindow(m_chkShowAdded, showSp);
    ShowWindow(m_chkFileNameOnly, showSp);
    ShowWindow(m_chkSubfolders, showSp);
    ShowWindow(m_chkIgnoreCase, showSp);
    ShowWindow(m_chkIgnoreWs, showSp);

    InvalidateRect(m_btnTabGeneral, nullptr, FALSE);
    InvalidateRect(m_btnTabAppearance, nullptr, FALSE);
    InvalidateRect(m_btnTabShortcuts, nullptr, FALSE);
    InvalidateRect(m_btnTabSidePanel, nullptr, FALSE);
    InvalidateRect(m_hwnd, nullptr, TRUE);
}

void SettingsDialog::OnPaintContent(HDC hdc, const RECT& content) {
    const ThemeColors& c = Colors();
    const int sideW = Sc(kSideW);
    const int footerY = content.bottom - Sc(kFooterH);

    RECT contentRc = { sideW, 0, content.right, footerY };
    HBRUSH cb = CreateSolidBrush(c.bgEditor);
    FillRect(hdc, &contentRc, cb);
    DeleteObject(cb);

    HPEN pen = CreatePen(PS_SOLID, 1, c.border);
    HPEN oldP = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, sideW, 0, nullptr);   LineTo(hdc, sideW, footerY);
    MoveToEx(hdc, 0, footerY, nullptr); LineTo(hdc, content.right, footerY);

    auto hline = [&](int y) { MoveToEx(hdc, Sc(152), Sc(y), nullptr); LineTo(hdc, Sc(592), Sc(y)); };
    if (m_activeTab == 0) { hline(43); hline(125); hline(233); }
    else if (m_activeTab == 1) { hline(43); hline(125); }
    else if (m_activeTab == 3) { hline(43); }

    SelectObject(hdc, oldP);
    DeleteObject(pen);
}

bool* SettingsDialog::CheckFlagFor(int id) {
    switch (id) {
    case IDC_SET_CHK_LINENUM:    return &m_working.showLineNumbers;
    case IDC_SET_CHK_SYNCSCROLL: return &m_working.syncScroll;
    case IDC_SET_CHK_ONLYDIFF:     return &m_working.onlyShowDiffFiles;
    case IDC_SET_CHK_SHOWDELETED:  return &m_working.showDeletedFiles;
    case IDC_SET_CHK_SHOWADDED:    return &m_working.showAddedFiles;
    case IDC_SET_CHK_FILENAMEONLY: return &m_working.compareByFileNameOnly;
    case IDC_SET_CHK_SUBFOLDERS:   return &m_working.includeSubfolders;
    case IDC_SET_CHK_IGNORECASE:   return &m_working.ignoreCase;
    case IDC_SET_CHK_IGNOREWS:     return &m_working.ignoreWhitespace;
    default: return nullptr;
    }
}

void SettingsDialog::PickDiffColor(int kind) {
    COLORREF cur = (kind == 0) ? m_working.EffectiveAddedColor()
                 : (kind == 1) ? m_working.EffectiveDeletedColor()
                               : m_working.EffectiveModifiedColor();
    ColorPickerDialog dlg;
    auto res = dlg.ShowModal(m_hwnd, GetModuleHandleW(nullptr), Theme(), cur, true);
    if (!res.accepted) return;
    if (res.isDefaultOrNone) {
        m_working.ResetDiffColorsToDefault();
    } else {
        m_working.useCustomDiffColors = true;
        if (kind == 0) m_working.colorAdded = res.color;
        else if (kind == 1) m_working.colorDeleted = res.color;
        else m_working.colorModified = res.color;
    }
    InvalidateRect(m_btnColAdded, nullptr, FALSE);
    InvalidateRect(m_btnColDeleted, nullptr, FALSE);
    InvalidateRect(m_btnColModified, nullptr, FALSE);
}

bool SettingsDialog::OnKey(UINT vk) {
    if (m_activeTab == 2 && m_grid.IsCapturing()) return m_grid.HandleKey(vk);
    return UiDialog::OnKey(vk);
}

bool SettingsDialog::OnMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) {
    result = 0;
    switch (msg) {
    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (!dis || dis->CtlType != ODT_BUTTON) return false;

        if (bool* flag = CheckFlagFor((int)dis->CtlID)) {
            HFONT of = (HFONT)SelectObject(dis->hDC, FontNormal());
            UiDrawCheckBox(dis, Theme(), *flag, Colors().bgEditor);
            SelectObject(dis->hDC, of);
            result = TRUE;
            return true;
        }
        if (dis->CtlID == IDC_SET_BTN_LANG_KO || dis->CtlID == IDC_SET_BTN_LANG_EN) {
            bool selected = (dis->CtlID == IDC_SET_BTN_LANG_KO) == (m_working.language == UiLang::Korean);
            HFONT of = (HFONT)SelectObject(dis->hDC, selected ? FontBold() : FontNormal());
            DrawFlatButtonBase(dis, Theme(), selected, false, false);
            SelectObject(dis->hDC, of);
            result = TRUE;
            return true;
        }
        bool isTab = (dis->CtlID == IDC_SET_TAB_GENERAL || dis->CtlID == IDC_SET_TAB_APPEARANCE ||
                      dis->CtlID == IDC_SET_TAB_SHORTCUTS || dis->CtlID == IDC_SET_TAB_SIDEPANEL);
        if (isTab) {
            bool active = (dis->CtlID == IDC_SET_TAB_GENERAL && m_activeTab == 0) ||
                          (dis->CtlID == IDC_SET_TAB_APPEARANCE && m_activeTab == 1) ||
                          (dis->CtlID == IDC_SET_TAB_SHORTCUTS && m_activeTab == 2) ||
                          (dis->CtlID == IDC_SET_TAB_SIDEPANEL && m_activeTab == 3);
            HFONT of = (HFONT)SelectObject(dis->hDC, active ? FontBold() : FontNormal());
            DrawFlatButtonBase(dis, Theme(), false, false, active, true);
            SelectObject(dis->hDC, of);
            result = TRUE;
            return true;
        }
        if (dis->CtlID == IDC_SET_BTN_COL_ADDED || dis->CtlID == IDC_SET_BTN_COL_DELETED || dis->CtlID == IDC_SET_BTN_COL_MODIFIED) {
            DrawFlatButtonBase(dis, Theme(), false, false, false);
            const ThemeColors& c = Colors();
            COLORREF swatchCol = (dis->CtlID == IDC_SET_BTN_COL_ADDED) ? m_working.EffectiveAddedColor()
                               : (dis->CtlID == IDC_SET_BTN_COL_DELETED) ? m_working.EffectiveDeletedColor()
                                                                         : m_working.EffectiveModifiedColor();
            const wchar_t* labelText = (dis->CtlID == IDC_SET_BTN_COL_ADDED) ? TrC(L"추가", L"diff")
                                     : (dis->CtlID == IDC_SET_BTN_COL_DELETED) ? TrC(L"삭제", L"diff")
                                                                               : TrC(L"변경", L"diff");

            int swSz = Sc(16);
            int sy = (dis->rcItem.top + dis->rcItem.bottom - swSz) / 2;
            RECT sw = { dis->rcItem.left + Sc(8), sy, dis->rcItem.left + Sc(8) + swSz, sy + swSz };
            HBRUSH sb = CreateSolidBrush(swatchCol);
            HPEN sp = CreatePen(PS_SOLID, 1, c.border);
            HBRUSH ob = (HBRUSH)SelectObject(dis->hDC, sb);
            HPEN op = (HPEN)SelectObject(dis->hDC, sp);
            RoundRect(dis->hDC, sw.left, sw.top, sw.right, sw.bottom, Sc(3), Sc(3));
            SelectObject(dis->hDC, op);
            SelectObject(dis->hDC, ob);
            DeleteObject(sb);
            DeleteObject(sp);

            HFONT of = (HFONT)SelectObject(dis->hDC, FontNormal());
            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, c.textPrimary);
            RECT tr = { sw.right + Sc(6), dis->rcItem.top, dis->rcItem.right - Sc(62), dis->rcItem.bottom };
            DrawTextW(dis->hDC, labelText, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            wchar_t hexBuf[16] = {};
            swprintf_s(hexBuf, L"#%02X%02X%02X", GetRValue(swatchCol), GetGValue(swatchCol), GetBValue(swatchCol));
            SetTextColor(dis->hDC, c.textSecondary);
            RECT hr = { dis->rcItem.right - Sc(62), dis->rcItem.top, dis->rcItem.right - Sc(7), dis->rcItem.bottom };
            DrawTextW(dis->hDC, hexBuf, -1, &hr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dis->hDC, of);
            result = TRUE;
            return true;
        }
        return false;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        const ThemeColors& c = Colors();
        SetTextColor(hdc, c.textPrimary);
        SetBkColor(hdc, c.bgEditor);
        result = (LRESULT)(m_contentBrush ? m_contentBrush : nullptr);
        return m_contentBrush != nullptr;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_SET_TAB_GENERAL)    { SwitchTab(0); return true; }
        if (id == IDC_SET_TAB_APPEARANCE) { SwitchTab(1); return true; }
        if (id == IDC_SET_TAB_SHORTCUTS)  { SwitchTab(2); return true; }
        if (id == IDC_SET_TAB_SIDEPANEL)  { SwitchTab(3); return true; }

        if (bool* flag = CheckFlagFor(id)) {
            *flag = !*flag;
            InvalidateRect(reinterpret_cast<HWND>(lp), nullptr, FALSE);
            return true;
        }
        if (id == IDC_SET_RAD_THEME_SYSTEM || id == IDC_SET_RAD_THEME_LIGHT || id == IDC_SET_RAD_THEME_DARK) {
            AppTheme t = (id == IDC_SET_RAD_THEME_SYSTEM) ? AppTheme::System
                       : (id == IDC_SET_RAD_THEME_LIGHT ? AppTheme::Light : AppTheme::Dark);
            m_working.theme = t;
            ChangeTheme(t);
            return true;
        }
        if (id == IDC_SET_BTN_COL_ADDED)    { PickDiffColor(0); return true; }
        if (id == IDC_SET_BTN_COL_DELETED)  { PickDiffColor(1); return true; }
        if (id == IDC_SET_BTN_COL_MODIFIED) { PickDiffColor(2); return true; }
        if (id == IDC_SET_BTN_COL_RESET) {
            m_working.ResetDiffColorsToDefault();
            InvalidateRect(m_btnColAdded, nullptr, FALSE);
            InvalidateRect(m_btnColDeleted, nullptr, FALSE);
            InvalidateRect(m_btnColModified, nullptr, FALSE);
            return true;
        }
        if (id == IDC_SET_BTN_RESET) {
            m_working.ResetShortcutsToDefault();
            RebuildShortcutRows();
            m_grid.SetRows(&m_rows);
            return true;
        }
        if (id == IDC_SET_BTN_LANG_KO || id == IDC_SET_BTN_LANG_EN) {
            UiLang lang = (id == IDC_SET_BTN_LANG_KO) ? UiLang::Korean : UiLang::English;
            if (lang != m_working.language) {
                m_working.language = lang;
                UiSetLanguage(lang);             // 설정창도 바로 선택한 언어로 바뀐다 (취소하면 되돌림)
                ApplyTexts();
            }
            InvalidateRect(m_btnLangKo, nullptr, FALSE);
            InvalidateRect(m_btnLangEn, nullptr, FALSE);
            return true;
        }
        if (id == IDC_SET_BTN_SAVE)   { EndModal(IDOK); return true; }
        if (id == IDC_SET_BTN_CANCEL) { EndModal(IDCANCEL); return true; }
        return false;
    }
    }
    return false;
}
