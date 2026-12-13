#include "MainWindowInternal.h"

namespace {

// IFileOpenDialog with an embedded "폴더 선택" button so users can pick either a file/ZIP or a folder in one dialog
class UnifiedFileFolderDialogEvents : public IFileDialogEvents, public IFileDialogControlEvents {
public:
    static constexpr DWORD kBtnSelectFolderId = 9001;
    std::wstring pickedFolderPath;

    // IUnknown
    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IFileDialogEvents)) {
            *ppv = static_cast<IFileDialogEvents*>(this);
            AddRef();
            return S_OK;
        }
        if (riid == __uuidof(IFileDialogControlEvents)) {
            *ppv = static_cast<IFileDialogControlEvents*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    IFACEMETHODIMP_(ULONG) AddRef() override { return ++m_ref; }
    IFACEMETHODIMP_(ULONG) Release() override {
        ULONG r = --m_ref;
        if (r == 0) delete this;
        return r;
    }

    // IFileDialogEvents
    IFACEMETHODIMP OnFileOk(IFileDialog*) override { return S_OK; }
    IFACEMETHODIMP OnFolderChanging(IFileDialog*, IShellItem*) override { return S_OK; }
    IFACEMETHODIMP OnFolderChange(IFileDialog*) override { return S_OK; }
    IFACEMETHODIMP OnSelectionChange(IFileDialog*) override { return S_OK; }
    IFACEMETHODIMP OnShareViolation(IFileDialog*, IShellItem*, FDE_SHAREVIOLATION_RESPONSE*) override { return E_NOTIMPL; }
    IFACEMETHODIMP OnTypeChange(IFileDialog*) override { return S_OK; }
    IFACEMETHODIMP OnOverwrite(IFileDialog*, IShellItem*, FDE_OVERWRITE_RESPONSE*) override { return E_NOTIMPL; }

    // IFileDialogControlEvents
    IFACEMETHODIMP OnItemSelected(IFileDialogCustomize*, DWORD, DWORD) override { return S_OK; }
    IFACEMETHODIMP OnButtonClicked(IFileDialogCustomize* pfdc, DWORD dwIDCtl) override {
        if (dwIDCtl != kBtnSelectFolderId || !pfdc) return S_OK;
        IFileDialog* pfd = nullptr;
        if (SUCCEEDED(pfdc->QueryInterface(IID_PPV_ARGS(&pfd))) && pfd) {
            IShellItem* psi = nullptr;
            bool gotFolder = false;
            if (SUCCEEDED(pfd->GetCurrentSelection(&psi)) && psi) {
                SFGAOF attr = 0;
                if (SUCCEEDED(psi->GetAttributes(SFGAO_FOLDER | SFGAO_STREAM, &attr)) &&
                    (attr & SFGAO_FOLDER) && !(attr & SFGAO_STREAM)) {
                    PWSTR pszPath = nullptr;
                    if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath) {
                        pickedFolderPath = pszPath;
                        CoTaskMemFree(pszPath);
                        gotFolder = true;
                    }
                }
                psi->Release();
            }
            if (!gotFolder && SUCCEEDED(pfd->GetFolder(&psi)) && psi) {
                PWSTR pszPath = nullptr;
                if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath) {
                    pickedFolderPath = pszPath;
                    CoTaskMemFree(pszPath);
                    gotFolder = true;
                }
                psi->Release();
            }
            if (gotFolder) {
                pfd->Close(S_OK);
            }
            pfd->Release();
        }
        return S_OK;
    }
    IFACEMETHODIMP OnCheckButtonToggled(IFileDialogCustomize*, DWORD, BOOL) override { return S_OK; }
    IFACEMETHODIMP OnControlActivating(IFileDialogCustomize*, DWORD) override { return S_OK; }

private:
    ULONG m_ref = 1;
};

} // namespace

bool BrowseFileOrFolderDialog(HWND hOwner, std::wstring& outPath) {
    IFileOpenDialog* pfd = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd))) || !pfd) {
        return false;
    }

    DWORD opts = 0;
    pfd->GetOptions(&opts);
    pfd->SetOptions((opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST) & ~FOS_PICKFOLDERS);
    pfd->SetTitle(Tr(L"비교할 파일 또는 폴더 선택"));

    const COMDLG_FILTERSPEC filters[] = {
        { Tr(L"모든 지원 파일 (*.*)"), L"*.*" },
        { Tr(L"텍스트/소스 파일"), L"*.txt;*.cpp;*.c;*.h;*.hpp;*.cs;*.java;*.py;*.js;*.ts;*.json;*.xml;*.html;*.css;*.md" },
        { Tr(L"ZIP 압축 파일 (*.zip)"), L"*.zip" }
    };
    pfd->SetFileTypes(ARRAYSIZE(filters), filters);

    auto* sink = new UnifiedFileFolderDialogEvents();
    DWORD cookie = 0;
    bool advised = SUCCEEDED(pfd->Advise(sink, &cookie));

    IFileDialogCustomize* pfdc = nullptr;
    if (SUCCEEDED(pfd->QueryInterface(IID_PPV_ARGS(&pfdc))) && pfdc) {
        pfdc->AddPushButton(UnifiedFileFolderDialogEvents::kBtnSelectFolderId, Tr(L"폴더 선택"));
        pfdc->Release();
    }

    HRESULT hr = pfd->Show(hOwner);
    bool accepted = false;
    if (!sink->pickedFolderPath.empty()) {
        outPath = sink->pickedFolderPath;
        accepted = true;
    } else if (SUCCEEDED(hr)) {
        IShellItem* psi = nullptr;
        if (SUCCEEDED(pfd->GetResult(&psi)) && psi) {
            PWSTR pszPath = nullptr;
            if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath) {
                outPath = pszPath;
                CoTaskMemFree(pszPath);
                accepted = true;
            }
            psi->Release();
        }
    }

    if (advised) pfd->Unadvise(cookie);
    sink->Release();
    pfd->Release();
    return accepted;
}

LRESULT CALLBACK MainWindow::DropPathEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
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

LRESULT CALLBACK MainWindow::FileListSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    WNDPROC orig = reinterpret_cast<WNDPROC>(GetPropW(hwnd, L"OPD_ORIG_PROC"));
    MainWindow* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(GetAncestor(hwnd, GA_ROOT), GWLP_USERDATA));
    if (msg == WM_MOUSEWHEEL && self) {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        int step = -(delta / WHEEL_DELTA) * 3;
        int top = (int)SendMessageW(hwnd, LB_GETTOPINDEX, 0, 0);
        SendMessageW(hwnd, LB_SETTOPINDEX, (WPARAM)(std::max)(0, top + step), 0);
        self->SyncListScrollbar();
        return 0;
    }
    if (msg == WM_NCDESTROY) {
        RemovePropW(hwnd, L"OPD_ORIG_PROC");
        if (orig) SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(orig));
    }
    return orig ? CallWindowProcW(orig, hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK MainWindow::ListContainerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
    case WM_SIZE:
        self->LayoutListContainer();
        return 0;
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wp;
        RECT rc = {};
        GetClientRect(hwnd, &rc);
        ThemeColors c = GetThemeColors(self->m_settings.theme);
        HBRUSH bg = CreateSolidBrush(c.bgPanel);
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);

        // Draw borders around upper & lower path inputs and top separator
        HPEN pen = CreatePen(PS_SOLID, 1, c.border);
        HPEN oldP = (HPEN)SelectObject(hdc, pen);
        HBRUSH eb = CreateSolidBrush(c.bgControl);
        HBRUSH oldB = (HBRUSH)SelectObject(hdc, eb);

        const int pad = Sc(8);
        const int tagW = Sc(16);
        const int tagGap = Sc(4);
        const int editX = pad + tagW + tagGap;
        const int btnW = Sc(30);
        const int gap = Sc(4);
        int editW = (std::max)(Sc(60), (int)(rc.right - rc.left) - editX - pad - btnW - gap);

        int y1 = Sc(8);
        Rectangle(hdc, editX, y1, editX + editW, y1 + Sc(26));

        int y2 = y1 + Sc(32);
        Rectangle(hdc, editX, y2, editX + editW, y2 + Sc(26));

        int sepY = y2 + Sc(34) + Sc(35);
        MoveToEx(hdc, 0, sepY, nullptr);
        LineTo(hdc, rc.right, sepY);

        SelectObject(hdc, oldB);
        SelectObject(hdc, oldP);
        DeleteObject(eb);
        DeleteObject(pen);
        return 1;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        ThemeColors c = GetThemeColors(self->m_settings.theme);
        SetTextColor(hdc, c.textSecondary);
        SetBkColor(hdc, c.bgPanel);
        return (LRESULT)self->m_panelBrush;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        ThemeColors c = GetThemeColors(self->m_settings.theme);
        SetTextColor(hdc, c.textPrimary);
        SetBkColor(hdc, c.bgControl);
        return (LRESULT)self->m_editBrush;
    }
    case WM_CTLCOLORLISTBOX: {
        ThemeColors c = GetThemeColors(self->m_settings.theme);
        SetBkColor((HDC)wp, c.bgEditor);
        return (LRESULT)self->m_editBrush;
    }
    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (!dis) break;
        if (dis->CtlType == ODT_BUTTON) {
            bool primary = (dis->CtlID == IDC_LP_BTN_REFRESH);
            DrawFlatButtonBase(dis, self->m_settings.theme, primary, false, false);
            if (dis->CtlID == IDC_LP_BTN_LEFT || dis->CtlID == IDC_LP_BTN_RIGHT) {
                ThemeColors c = GetThemeColors(self->m_settings.theme);
                DrawFolderGdiIcon(dis->hDC, dis->rcItem, c.textPrimary);
            }
            return TRUE;
        }
        if (dis->CtlType == ODT_LISTBOX && dis->CtlID == IDC_LP_LISTBOX) {
            ThemeColors c = GetThemeColors(self->m_settings.theme);
            HDC hdc = dis->hDC;
            RECT rc = dis->rcItem;

            if (dis->itemID == (UINT)-1 || (int)dis->itemID >= (int)self->m_visibleFileIndices.size()) {
                HBRUSH bg = CreateSolidBrush(c.bgEditor);
                FillRect(hdc, &rc, bg);
                DeleteObject(bg);
                return TRUE;
            }

            int realIdx = self->m_visibleFileIndices[dis->itemID];
            const DiffFileItem& item = self->m_allScannedFiles[realIdx];
            bool isDiff = (item.status != FileDiffStatus::Same);
            bool selected = (dis->itemState & ODS_SELECTED) != 0;

            // 본문과 동일한 설정 색으로 차이 항목 배경 강조 (삭제=빨강, 추가=파랑, 변경=초록)
            COLORREF rowBg = c.bgEditor;
            const wchar_t* badgeText = L"";
            if (item.status == FileDiffStatus::Modified) {
                rowBg = self->m_settings.EffectiveModifiedColor();
                badgeText = L"D";
            } else if (item.status == FileDiffStatus::LeftOnly) {
                rowBg = self->m_settings.EffectiveDeletedColor();
                badgeText = L"L";
            } else if (item.status == FileDiffStatus::RightOnly) {
                rowBg = self->m_settings.EffectiveAddedColor();
                badgeText = L"R";
            }
            if (selected) {
                rowBg = BlendWinColor(c.accent, rowBg, 65);
            }

            HBRUSH bgBr = CreateSolidBrush(rowBg);
            FillRect(hdc, &rc, bgBr);
            DeleteObject(bgBr);

            HPEN sepPen = CreatePen(PS_SOLID, 1, BlendWinColor(c.border, rowBg, 120));
            HPEN oldP = (HPEN)SelectObject(hdc, sepPen);
            MoveToEx(hdc, rc.left, rc.bottom - 1, nullptr);
            LineTo(hdc, rc.right, rc.bottom - 1);
            SelectObject(hdc, oldP);
            DeleteObject(sepPen);

            SetBkMode(hdc, TRANSPARENT);
            HFONT oldF = (HFONT)SelectObject(hdc, isDiff ? self->m_uiBoldFont : self->m_uiFont);

            int badgeW = (badgeText[0] != L'\0') ? Sc(24) : 0;
            RECT badgeRc = { rc.right - badgeW - Sc(6), rc.top, rc.right - Sc(6), rc.bottom };
            if (badgeW > 0) {
                SetTextColor(hdc, c.textSecondary);
                DrawTextW(hdc, badgeText, -1, &badgeRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }

            RECT nameRc = { rc.left + Sc(8), rc.top, badgeRc.left - Sc(4), rc.bottom };
            SetTextColor(hdc, c.textPrimary);
            DrawTextW(hdc, item.relPath.c_str(), -1, &nameRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);

            SelectObject(hdc, oldF);
            return TRUE;
        }
        break;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (id == IDC_LP_BTN_LEFT) {
            self->BrowsePathIntoEdit(self->m_editLeftPath, self->m_btnPickLeft);
            return 0;
        }
        if (id == IDC_LP_BTN_RIGHT) {
            self->BrowsePathIntoEdit(self->m_editRightPath, self->m_btnPickRight);
            return 0;
        }
        if (id == IDC_LP_BTN_REFRESH) {
            self->RefreshFileList();
            return 0;
        }
        if (id == IDC_LP_LISTBOX && code == LBN_DBLCLK) {
            int sel = (int)SendMessageW(self->m_fileListBox, LB_GETCURSEL, 0, 0);
            if (sel != LB_ERR) {
                self->OpenFileItemInTab(sel);
            }
            return 0;
        }
        break;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void MainWindow::BrowsePathIntoEdit(HWND hEdit, HWND) {
    std::wstring chosen;
    if (BrowseFileOrFolderDialog(m_hwnd, chosen)) {
        SetWindowTextW(hEdit, chosen.c_str());
    }
}

void MainWindow::ShowListPanelOptionsMenu(const RECT& btnScreenRect) {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING | (m_settings.onlyShowDiffFiles ? MF_CHECKED : MF_UNCHECKED),
        IDM_LP_OPT_ONLYDIFF, Tr(L"차이 있는 파일만 표시"));
    AppendMenuW(hMenu, MF_STRING | (m_settings.showDeletedFiles ? MF_CHECKED : MF_UNCHECKED),
        IDM_LP_OPT_SHOWDELETED, Tr(L"삭제된 파일 표시"));
    AppendMenuW(hMenu, MF_STRING | (m_settings.showAddedFiles ? MF_CHECKED : MF_UNCHECKED),
        IDM_LP_OPT_SHOWADDED, Tr(L"추가된 파일 표시"));
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING | (m_settings.compareByFileNameOnly ? MF_CHECKED : MF_UNCHECKED),
        IDM_LP_OPT_FILENAMEONLY, Tr(L"파일명으로만 비교"));
    AppendMenuW(hMenu, MF_STRING | (m_settings.includeSubfolders ? MF_CHECKED : MF_UNCHECKED),
        IDM_LP_OPT_SUBFOLDERS, Tr(L"하위 폴더 포함 비교"));
    AppendMenuW(hMenu, MF_STRING | (m_settings.ignoreCase ? MF_CHECKED : MF_UNCHECKED),
        IDM_LP_OPT_IGNORECASE, Tr(L"대소문자 구분 안 함"));
    AppendMenuW(hMenu, MF_STRING | (m_settings.ignoreWhitespace ? MF_CHECKED : MF_UNCHECKED),
        IDM_LP_OPT_IGNOREWS, Tr(L"공백 무시 비교"));

    int cmd = TrackPopupMenu(hMenu, TPM_RIGHTALIGN | TPM_TOPALIGN | TPM_RETURNCMD,
        btnScreenRect.right, btnScreenRect.bottom + 2, 0, m_hwnd, nullptr);
    DestroyMenu(hMenu);

    if (cmd == 0) return;

    bool diffRuleChanged = false;
    switch (cmd) {
    case IDM_LP_OPT_ONLYDIFF:
        m_settings.onlyShowDiffFiles = !m_settings.onlyShowDiffFiles;
        break;
    case IDM_LP_OPT_SHOWDELETED:
        m_settings.showDeletedFiles = !m_settings.showDeletedFiles;
        break;
    case IDM_LP_OPT_SHOWADDED:
        m_settings.showAddedFiles = !m_settings.showAddedFiles;
        break;
    case IDM_LP_OPT_FILENAMEONLY:
        m_settings.compareByFileNameOnly = !m_settings.compareByFileNameOnly;
        break;
    case IDM_LP_OPT_SUBFOLDERS:
        m_settings.includeSubfolders = !m_settings.includeSubfolders;
        break;
    case IDM_LP_OPT_IGNORECASE:
        m_settings.ignoreCase = !m_settings.ignoreCase;
        diffRuleChanged = true;
        break;
    case IDM_LP_OPT_IGNOREWS:
        m_settings.ignoreWhitespace = !m_settings.ignoreWhitespace;
        diffRuleChanged = true;
        break;
    default:
        return;
    }

    m_settings.Save(GetSettingsFilePath());

    if (diffRuleChanged) {
        m_splitView.SetOptions(
            m_settings.showLineNumbers,
            m_settings.syncScroll,
            m_settings.ignoreCase,
            m_settings.ignoreWhitespace);
        for (auto& tab : m_tabs) {
            tab->diff = ComputeSideBySideDiff(
                tab->leftLines, tab->rightLines,
                tab->rightExists, tab->leftExists,
                m_settings.ignoreCase, m_settings.ignoreWhitespace);
        }
        m_splitView.RefreshScrollbars();
        InvalidateRect(m_splitView.GetHwnd(), nullptr, FALSE);
        SyncMinimapState();
        UpdateCopyBlockButtonsState();
    }

    if (!m_allScannedFiles.empty() ||
        (GetWindowTextLengthW(m_editLeftPath) > 0 && GetWindowTextLengthW(m_editRightPath) > 0)) {
        RefreshFileList();
    }
}

void MainWindow::SyncListScrollbar() {
    if (!m_fileListBox || !m_listScroll.GetHwnd()) return;
    int total = (int)SendMessageW(m_fileListBox, LB_GETCOUNT, 0, 0);
    int top = (int)SendMessageW(m_fileListBox, LB_GETTOPINDEX, 0, 0);
    RECT rc = {};
    GetClientRect(m_fileListBox, &rc);
    int itemH = (std::max)(1, (int)SendMessageW(m_fileListBox, LB_GETITEMHEIGHT, 0, 0));
    int page = (std::max)(1, (int)((rc.bottom - rc.top) / itemH));
    m_listScroll.SetRange(0, total, page, top);
}

void MainWindow::RefreshFileList() {
    auto readEdit = [](HWND h) {
        int len = GetWindowTextLengthW(h);
        std::wstring s(len, 0);
        if (len > 0) GetWindowTextW(h, &s[0], len + 1);
        return s;
    };

    std::wstring leftPath = readEdit(m_editLeftPath);
    std::wstring rightPath = readEdit(m_editRightPath);
    m_settings.lastLeftPath = leftPath;
    m_settings.lastRightPath = rightPath;

    m_allScannedFiles = ScanCompareTargets(
        leftPath, rightPath,
        m_settings.includeSubfolders,
        m_settings.ignoreCase,
        m_settings.ignoreWhitespace,
        m_settings.compareByFileNameOnly);

    m_visibleFileIndices.clear();
    SendMessageW(m_fileListBox, LB_RESETCONTENT, 0, 0);

    int diffCount = 0;
    for (int i = 0; i < (int)m_allScannedFiles.size(); ++i) {
        FileDiffStatus st = m_allScannedFiles[i].status;
        bool isDiff = (st != FileDiffStatus::Same);
        if (isDiff) ++diffCount;

        bool visible = false;
        if (m_settings.onlyShowDiffFiles) {
            // 차이 있는 파일만 표시: 양쪽에 모두 존재하면서 차이가 있는 파일만 표시
            visible = (st == FileDiffStatus::Modified);
        } else {
            if (st == FileDiffStatus::Same || st == FileDiffStatus::Modified) {
                visible = true;
            } else if (st == FileDiffStatus::LeftOnly) {
                visible = m_settings.showDeletedFiles;
            } else if (st == FileDiffStatus::RightOnly) {
                visible = m_settings.showAddedFiles;
            }
        }
        if (!visible) continue;

        m_visibleFileIndices.push_back(i);
        SendMessageW(m_fileListBox, LB_ADDSTRING, 0, (LPARAM)m_allScannedFiles[i].relPath.c_str());
    }

    m_listDiffCount = diffCount;
    UpdateListTitle();
    SyncListScrollbar();

    // 단일 파일 1:1 비교인 경우 바로 첫 항목을 열어준다 (수정 없는 empty 탭만 있을 때도 교체)
    bool canAutoOpenSingle = m_tabs.empty() ||
        (m_tabs.size() == 1 && m_tabs[0]->isEmptyScratch && !m_tabs[0]->IsDirty());
    if (m_visibleFileIndices.size() == 1 && canAutoOpenSingle) {
        OpenFileItemInTab(0);
    }
}

// 리스트 패널 제목: "리스트 <차이 있는 파일 수>/<전체 파일 수>" (스캔 결과가 없으면 "리스트")
void MainWindow::UpdateListTitle() {
    if (m_allScannedFiles.empty()) {
        m_listPanel.SetTitleText(Tr(L"리스트"));
        return;
    }
    wchar_t titleBuf[96] = {};
    swprintf_s(titleBuf, Tr(L"리스트 %d/%d"), m_listDiffCount, (int)m_allScannedFiles.size());
    m_listPanel.SetTitleText(titleBuf);
}
