#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include "Theme.h"
#include "DiffEngine.h"
#include "FlatControls.h"

struct UndoSnapshot {
    std::vector<std::wstring> leftLines;
    std::vector<std::wstring> rightLines;
    bool leftModified = false;
    bool rightModified = false;
    bool isEmptyScratch = false;
};

struct DiffDocumentTab {
    DiffFileItem item;
    std::vector<std::wstring> leftLines;
    std::vector<std::wstring> rightLines;
    TextEncoding leftEncoding = TextEncoding::Utf8;
    TextEncoding rightEncoding = TextEncoding::Utf8;
    bool leftExists = false;
    bool rightExists = false;
    bool leftModified = false;
    bool rightModified = false;

    SideBySideDiffResult diff;
    int scrollY = 0;
    int scrollX = 0;
    int scrollYRight = 0; // used when syncScroll == false
    int scrollXRight = 0;

    int activeSide = 1; // 0 = Left, 1 = Right
    int caretRow = 0;
    int caretCol = 0;
    int anchorRow = 0;
    int anchorCol = 0;

    bool isEmptyScratch = false;

    std::vector<UndoSnapshot> undoStack;

    bool IsDirty() const { return leftModified || rightModified; }
};

class DiffSplitView {
public:
    bool Create(HWND hParent, HINSTANCE hInst);
    HWND GetHwnd() const { return m_hwnd; }

    void SetDocument(DiffDocumentTab* doc);
    DiffDocumentTab* GetDocument() const { return m_doc; }

    void SetTheme(AppTheme theme);
    void SetFontSpec(const std::wstring& fontName, int ptSize);
    void SetDiffColors(COLORREF added, COLORREF deleted, COLORREF modified);
    void SetOptions(bool showLineNumbers, bool syncScroll, bool ignoreCase, bool ignoreWhitespace);

    void RefreshScrollbars();
    void JumpToRow(int rowIdx);
    bool NavigateDiff(bool next);
    bool CanCopyCurrentDiffBlock() const;
    bool CopyCurrentDiffBlock(bool toRight);
    void GetVisibleRowRange(int& outFirstRow, int& outVisibleRows) const;
    bool FindTextQuery(const std::wstring& query, bool forward, bool matchCase);
    void ClearSearchHighlight();

    std::function<void()> onDocumentModified;
    std::function<void()> onViewChanged;

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    struct LayoutMetrics {
        RECT client = {};
        int headerH = 0;
        int rowH = 0;
        int gutterW = 0;
        int scrollW = 0;
        int scrollH = 0;
        int midX = 0;
        RECT leftHeader = {};
        RECT rightHeader = {};
        RECT leftGutter = {};
        RECT leftText = {};
        RECT rightGutter = {};
        RECT rightText = {};
        int visibleRows = 1;
        int maxLineCols = 1;
    };

    LayoutMetrics ComputeMetrics() const;
    void LayoutChildScrollbars();
    void NotifyViewChanged();
    void GetCurrentDiffBlockInfo(int& outCurrentBlock, int& outTotalBlocks) const;
    bool FindCaretDiffBlockRange(int& outStartRow, int& outEndRow) const;
    void Paint(HDC hdc);
    void PaintPaneHeader(HDC hdc, const RECT& rc, bool isRight, const ThemeColors& c);
    void PaintPaneBody(HDC hdc, const LayoutMetrics& m, bool isRight, const ThemeColors& c);

    void EnsureCaretVisible();
    void PushUndo();
    void PerformUndo();
    void CopySelectionToClipboard();
    void PasteFromClipboard();
    void RecomputeLiveDiff();
    int ResolveEditableLineIndex(bool isRight, int rowIdx, bool createIfMissing);
    void InsertTextAtCaret(const std::wstring& text);
    void HandleBackspace();
    void HandleDelete();
    void HandleEnter();
    bool HasSelection() const;
    void DeleteSelectionIfAny();
    void HitTestPoint(POINT pt, int& outSide, int& outRow, int& outCol) const;
    int CharIndexFromVisualX(const std::wstring& line, int visX) const;
    int VisualXFromCharIndex(const std::wstring& line, int charIdx) const;

    HWND m_hwnd = nullptr;
    HINSTANCE m_hInst = nullptr;
    DiffDocumentTab* m_doc = nullptr;

    AppTheme m_theme = AppTheme::Light;
    std::wstring m_fontName = L"D2Coding";
    int m_fontSize = 10;
    HFONT m_codeFont = nullptr;
    HFONT m_uiFont = nullptr;
    HFONT m_uiBoldFont = nullptr;
    int m_charW = 8;
    int m_lineH = 20;

    COLORREF m_colAdded = RGB(219, 234, 254);
    COLORREF m_colDeleted = RGB(254, 226, 226);
    COLORREF m_colModified = RGB(220, 252, 231);

    bool m_showLineNumbers = true;
    bool m_syncScroll = true;
    bool m_ignoreCase = false;
    bool m_ignoreWhitespace = false;

    FlatScrollbar m_scrollLeft;
    FlatScrollbar m_scrollRight;
    FlatScrollbar m_scrollLeftH;
    FlatScrollbar m_scrollRightH;

    bool m_selecting = false;
    std::wstring m_searchQuery;
    bool m_searchMatchCase = false;
    int m_searchMatchRow = -1;
    int m_searchMatchSide = -1;
    int m_searchMatchCol = -1;
};
