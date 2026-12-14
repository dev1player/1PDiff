#include "DiffSplitView.h"
#include "ui/UiI18n.h"
#include <windowsx.h>
#include <algorithm>
#include <cstdio>
#include <cwctype>

namespace {
const wchar_t* kDiffSplitViewClass = L"1PDiffSplitView";
constexpr int kTabWidth = 4;

COLORREF BlendColor(COLORREF a, COLORREF b, int alphaA /* 0..255 */) {
    int inv = 255 - alphaA;
    int r = (GetRValue(a) * alphaA + GetRValue(b) * inv) / 255;
    int g = (GetGValue(a) * alphaA + GetGValue(b) * inv) / 255;
    int bl = (GetBValue(a) * alphaA + GetBValue(b) * inv) / 255;
    return RGB(r, g, bl);
}

std::wstring EncodingLabel(TextEncoding enc) {
    switch (enc) {
    case TextEncoding::Utf8:    return L"UTF-8";
    case TextEncoding::Utf8Bom: return L"UTF-8 BOM";
    case TextEncoding::Utf16Le: return L"UTF-16 LE";
    case TextEncoding::Utf16Be: return L"UTF-16 BE";
    case TextEncoding::Ansi:    return L"ANSI";
    default:                    return L"UTF-8";
    }
}

std::wstring ExpandTabs(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    int col = 0;
    for (wchar_t ch : s) {
        if (ch == L'\t') {
            int spaces = kTabWidth - (col % kTabWidth);
            out.append(spaces, L' ');
            col += spaces;
        } else {
            out.push_back(ch);
            ++col;
        }
    }
    return out;
}

size_t FindSubstring(const std::wstring& hay, const std::wstring& needle, size_t startPos, bool matchCase) {
    if (needle.empty() || startPos > hay.size()) return std::wstring::npos;
    if (matchCase) return hay.find(needle, startPos);
    for (size_t i = startPos; i + needle.size() <= hay.size(); ++i) {
        bool ok = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            if (towlower(hay[i + j]) != towlower(needle[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return i;
    }
    return std::wstring::npos;
}

} // namespace

bool DiffSplitView::Create(HWND hParent, HINSTANCE hInst) {
    m_hInst = hInst;
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_IBEAM);
    wc.lpszClassName = kDiffSplitViewClass;
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    RegisterClassExW(&wc);

    m_uiFont = CreateFontW(-Sc(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"맑은 고딕");
    m_uiBoldFont = CreateFontW(-Sc(12), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"맑은 고딕");

    m_hwnd = CreateWindowExW(0, kDiffSplitViewClass, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, 0, 600, 400, hParent, nullptr, hInst, this);
    if (!m_hwnd) return false;

    m_scrollLeft.Create(m_hwnd, hInst);
    m_scrollLeft.onScrollTo = [this](int newPos) {
        if (!m_doc) return;
        m_doc->scrollY = newPos;
        if (m_syncScroll) m_doc->scrollYRight = newPos;
        RefreshScrollbars();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
    };

    m_scrollRight.Create(m_hwnd, hInst);
    m_scrollRight.onScrollTo = [this](int newPos) {
        if (!m_doc) return;
        if (m_syncScroll) {
            m_doc->scrollY = newPos;
            m_doc->scrollYRight = newPos;
        } else {
            m_doc->scrollYRight = newPos;
        }
        RefreshScrollbars();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
    };

    m_scrollLeftH.Create(m_hwnd, hInst, 0, false, true);
    m_scrollLeftH.onScrollTo = [this](int newPos) {
        if (!m_doc) return;
        m_doc->scrollX = newPos;
        if (m_syncScroll) m_doc->scrollXRight = newPos;
        RefreshScrollbars();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
    };

    m_scrollRightH.Create(m_hwnd, hInst, 0, false, true);
    m_scrollRightH.onScrollTo = [this](int newPos) {
        if (!m_doc) return;
        if (m_syncScroll) {
            m_doc->scrollX = newPos;
            m_doc->scrollXRight = newPos;
        } else {
            m_doc->scrollXRight = newPos;
        }
        RefreshScrollbars();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
    };

    SetFontSpec(m_fontName, m_fontSize);
    SetTheme(m_theme);
    return true;
}

void DiffSplitView::NotifyViewChanged() {
    if (onViewChanged) onViewChanged();
}

void DiffSplitView::GetVisibleRowRange(int& outFirstRow, int& outVisibleRows) const {
    LayoutMetrics m = ComputeMetrics();
    outFirstRow = m_doc ? m_doc->scrollY : 0;
    outVisibleRows = m.visibleRows;
}

void DiffSplitView::SetDocument(DiffDocumentTab* doc) {
    m_doc = doc;
    m_searchMatchRow = -1;
    m_searchMatchSide = -1;
    m_searchMatchCol = -1;
    LayoutChildScrollbars();
    RefreshScrollbars();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

void DiffSplitView::SetTheme(AppTheme theme) {
    m_theme = theme;
    m_scrollLeft.SetTheme(theme);
    m_scrollRight.SetTheme(theme);
    m_scrollLeftH.SetTheme(theme);
    m_scrollRightH.SetTheme(theme);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void DiffSplitView::SetFontSpec(const std::wstring& fontName, int ptSize) {
    m_fontName = fontName;
    m_fontSize = ptSize;
    if (m_codeFont) DeleteObject(m_codeFont);

    HDC dc = GetDC(m_hwnd);
    int px = MulDiv(ptSize, GetDeviceCaps(dc, LOGPIXELSY), 72);
    m_codeFont = CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        FIXED_PITCH | FF_MODERN, m_fontName.c_str());

    HFONT oldF = (HFONT)SelectObject(dc, m_codeFont);
    TEXTMETRICW tm = {};
    GetTextMetricsW(dc, &tm);
    m_charW = (std::max)(4, (int)tm.tmAveCharWidth);
    m_lineH = (std::max)(Sc(16), (int)(tm.tmHeight + tm.tmExternalLeading + Sc(4)));
    SelectObject(dc, oldF);
    ReleaseDC(m_hwnd, dc);

    LayoutChildScrollbars();
    RefreshScrollbars();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

void DiffSplitView::SetDiffColors(COLORREF added, COLORREF deleted, COLORREF modified) {
    m_colAdded = added;
    m_colDeleted = deleted;
    m_colModified = modified;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void DiffSplitView::SetOptions(bool showLineNumbers, bool syncScroll, bool ignoreCase, bool ignoreWhitespace) {
    m_showLineNumbers = showLineNumbers;
    m_syncScroll = syncScroll;
    if (m_syncScroll && m_doc) {
        m_doc->scrollYRight = m_doc->scrollY;
        m_doc->scrollXRight = m_doc->scrollX;
    }
    m_ignoreCase = ignoreCase;
    m_ignoreWhitespace = ignoreWhitespace;
    LayoutChildScrollbars();
    RefreshScrollbars();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

DiffSplitView::LayoutMetrics DiffSplitView::ComputeMetrics() const {
    LayoutMetrics m;
    if (!m_hwnd) return m;
    GetClientRect(m_hwnd, &m.client);
    int w = m.client.right - m.client.left;
    int h = m.client.bottom - m.client.top;
    m.headerH = Sc(26);
    m.rowH = (std::max)(Sc(16), m_lineH);
    m.scrollW = Sc(12);
    m.scrollH = Sc(12);
    m.midX = w / 2;

    int maxLines = 1;
    if (m_doc) {
        maxLines = (std::max)(1, (int)(std::max)(m_doc->leftLines.size(), m_doc->rightLines.size()));
    }
    int digits = 1;
    while (maxLines >= 10) { maxLines /= 10; ++digits; }
    digits = (std::max)(3, digits);
    m.gutterW = m_showLineNumbers ? (digits * m_charW + Sc(14)) : 0;

    m.leftHeader  = { 0, 0, m.midX, m.headerH };
    m.rightHeader = { m.midX + 1, 0, w, m.headerH };

    int bodyBottom = (std::max)(m.headerH, h - m.scrollH);
    m.leftGutter  = { 0, m.headerH, m.gutterW, bodyBottom };
    m.leftText    = { m.gutterW, m.headerH, (std::max)(m.gutterW, m.midX - m.scrollW), bodyBottom };

    m.rightGutter = { m.midX + 1, m.headerH, m.midX + 1 + m.gutterW, bodyBottom };
    m.rightText   = { m.midX + 1 + m.gutterW, m.headerH, (std::max)(m.midX + 1 + m.gutterW, w - m.scrollW), bodyBottom };

    int bodyH = (std::max)(1, bodyBottom - m.headerH);
    m.visibleRows = (std::max)(1, bodyH / m.rowH);
    int textW = (std::max)(m_charW, (int)(m.leftText.right - m.leftText.left));
    m.maxLineCols = (std::max)(1, textW / m_charW);
    return m;
}

void DiffSplitView::LayoutChildScrollbars() {
    if (!m_hwnd) return;
    LayoutMetrics m = ComputeMetrics();
    int h = m.client.bottom - m.client.top;
    int bodyH = (std::max)(0, h - m.headerH - m.scrollH);
    if (m_scrollLeft.GetHwnd()) {
        MoveWindow(m_scrollLeft.GetHwnd(), m.midX - m.scrollW, m.headerH, m.scrollW, bodyH, TRUE);
    }
    if (m_scrollRight.GetHwnd()) {
        MoveWindow(m_scrollRight.GetHwnd(), m.client.right - m.scrollW, m.headerH, m.scrollW, bodyH, TRUE);
    }
    int hScrollY = (std::max)(m.headerH, h - m.scrollH);
    if (m_scrollLeftH.GetHwnd()) {
        MoveWindow(m_scrollLeftH.GetHwnd(), 0, hScrollY, (std::max)(0, m.midX - m.scrollW), m.scrollH, TRUE);
    }
    if (m_scrollRightH.GetHwnd()) {
        MoveWindow(m_scrollRightH.GetHwnd(), m.midX + 1, hScrollY,
            (std::max)(0, (int)(m.client.right - m.scrollW - (m.midX + 1))), m.scrollH, TRUE);
    }
}

void DiffSplitView::RefreshScrollbars() {
    LayoutMetrics m = ComputeMetrics();
    int totalRows = m_doc ? (int)m_doc->diff.rows.size() : 0;
    int maxScroll = (std::max)(0, totalRows - m.visibleRows);
    if (m_doc) {
        m_doc->scrollY = (std::max)(0, (std::min)(maxScroll, m_doc->scrollY));
        if (m_syncScroll) m_doc->scrollYRight = m_doc->scrollY;
        else m_doc->scrollYRight = (std::max)(0, (std::min)(maxScroll, m_doc->scrollYRight));
    }
    int posL = m_doc ? m_doc->scrollY : 0;
    int posR = m_doc ? (m_syncScroll ? m_doc->scrollY : m_doc->scrollYRight) : 0;
    m_scrollLeft.SetRange(0, totalRows, m.visibleRows, posL);
    m_scrollRight.SetRange(0, totalRows, m.visibleRows, posR);

    int maxLeftCols = 1;
    int maxRightCols = 1;
    if (m_doc) {
        for (const auto& row : m_doc->diff.rows) {
            maxLeftCols = (std::max)(maxLeftCols, (int)ExpandTabs(row.leftText).size());
            maxRightCols = (std::max)(maxRightCols, (int)ExpandTabs(row.rightText).size());
        }
    }
    int leftPage = (std::max)(1, (int)((m.leftText.right - m.leftText.left - Sc(6)) / m_charW));
    int rightPage = (std::max)(1, (int)((m.rightText.right - m.rightText.left - Sc(6)) / m_charW));
    int maxLeftScroll = (std::max)(0, maxLeftCols - leftPage);
    int maxRightScroll = (std::max)(0, maxRightCols - rightPage);
    if (m_doc) {
        m_doc->scrollX = (std::max)(0, (std::min)(maxLeftScroll, m_doc->scrollX));
        if (m_syncScroll) m_doc->scrollXRight = m_doc->scrollX;
        else m_doc->scrollXRight = (std::max)(0, (std::min)(maxRightScroll, m_doc->scrollXRight));
    }
    int posXLeft = m_doc ? m_doc->scrollX : 0;
    int posXRight = m_doc ? (m_syncScroll ? m_doc->scrollX : m_doc->scrollXRight) : 0;
    m_scrollLeftH.SetRange(0, maxLeftCols, leftPage, posXLeft);
    m_scrollRightH.SetRange(0, maxRightCols, rightPage, posXRight);
}

void DiffSplitView::JumpToRow(int rowIdx) {
    if (!m_doc || m_doc->diff.rows.empty()) return;
    LayoutMetrics m = ComputeMetrics();
    int maxRow = (int)m_doc->diff.rows.size() - 1;
    rowIdx = (std::max)(0, (std::min)(maxRow, rowIdx));
    int targetTop = (std::max)(0, rowIdx - m.visibleRows / 3);
    m_doc->scrollY = targetTop;
    m_doc->scrollYRight = targetTop;
    m_doc->caretRow = rowIdx;
    m_doc->caretCol = 0;
    m_doc->anchorRow = rowIdx;
    m_doc->anchorCol = 0;
    RefreshScrollbars();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

bool DiffSplitView::NavigateDiff(bool next) {
    if (!m_doc || m_doc->diff.hunkStartRows.empty()) return false;
    const auto& hunks = m_doc->diff.hunkStartRows;
    int cur = m_doc->caretRow;
    if (next) {
        for (int hr : hunks) {
            if (hr > cur) {
                JumpToRow(hr);
                return true;
            }
        }
        JumpToRow(hunks.front());
        return true;
    } else {
        for (int i = (int)hunks.size() - 1; i >= 0; --i) {
            if (hunks[i] < cur) {
                JumpToRow(hunks[i]);
                return true;
            }
        }
        JumpToRow(hunks.back());
        return true;
    }
}

void DiffSplitView::GetCurrentDiffBlockInfo(int& outCurrentBlock, int& outTotalBlocks) const {
    outCurrentBlock = 0;
    outTotalBlocks = 0;
    if (!m_doc) return;
    const auto& hunks = m_doc->diff.hunkStartRows;
    const auto& rows = m_doc->diff.rows;
    outTotalBlocks = (int)hunks.size();
    if (outTotalBlocks == 0 || rows.empty()) return;

    int cur = (std::max)(0, (std::min)((int)rows.size() - 1, m_doc->caretRow));
    for (int h = 0; h < outTotalBlocks; ++h) {
        int startR = hunks[h];
        int endR = startR;
        while (endR + 1 < (int)rows.size() && rows[endR + 1].kind != DiffRowKind::Equal) {
            ++endR;
        }
        if (cur >= startR && cur <= endR) {
            outCurrentBlock = h + 1;
            return;
        }
    }
}

bool DiffSplitView::FindCaretDiffBlockRange(int& outStartRow, int& outEndRow) const {
    outStartRow = -1;
    outEndRow = -1;
    if (!m_doc || m_doc->diff.rows.empty()) return false;
    const auto& rows = m_doc->diff.rows;
    int cur = (std::max)(0, (std::min)((int)rows.size() - 1, m_doc->caretRow));
    if (rows[cur].kind == DiffRowKind::Equal) return false;

    int s = cur;
    while (s > 0 && rows[s - 1].kind != DiffRowKind::Equal) {
        --s;
    }
    int e = cur;
    while (e + 1 < (int)rows.size() && rows[e + 1].kind != DiffRowKind::Equal) {
        ++e;
    }
    outStartRow = s;
    outEndRow = e;
    return true;
}

bool DiffSplitView::CanCopyCurrentDiffBlock() const {
    int s = -1, e = -1;
    return FindCaretDiffBlockRange(s, e);
}

bool DiffSplitView::CopyCurrentDiffBlock(bool toRight) {
    int startRow = -1, endRow = -1;
    if (!FindCaretDiffBlockRange(startRow, endRow)) return false;

    bool srcIsRight = !toRight;
    bool dstIsRight = toRight;
    const auto& rows = m_doc->diff.rows;

    // 1. Collect source lines belonging to this diff block
    std::vector<std::wstring> srcBlockLines;
    for (int r = startRow; r <= endRow; ++r) {
        int srcLn = srcIsRight ? rows[r].rightLineNum : rows[r].leftLineNum;
        if (srcLn > 0) {
            srcBlockLines.push_back(srcIsRight ? rows[r].rightText : rows[r].leftText);
        }
    }

    // 2. Find destination line span [dstFirstLine, dstLastLine] (1-based) in this diff block
    int dstFirstLine = -1;
    int dstLastLine = -1;
    for (int r = startRow; r <= endRow; ++r) {
        int dstLn = dstIsRight ? rows[r].rightLineNum : rows[r].leftLineNum;
        if (dstLn > 0) {
            if (dstFirstLine < 0) dstFirstLine = dstLn;
            dstLastLine = dstLn;
        }
    }

    PushUndo();

    auto& dstLines = dstIsRight ? m_doc->rightLines : m_doc->leftLines;
    if (dstFirstLine > 0 && dstLastLine >= dstFirstLine && dstLastLine <= (int)dstLines.size()) {
        int startIdx = dstFirstLine - 1;
        int count = dstLastLine - dstFirstLine + 1;
        dstLines.erase(dstLines.begin() + startIdx, dstLines.begin() + startIdx + count);
        dstLines.insert(dstLines.begin() + startIdx, srcBlockLines.begin(), srcBlockLines.end());
    } else {
        // Destination had 0 lines in this block: find nearest preceding destination line
        int prevDstLine = 0;
        for (int r = startRow - 1; r >= 0; --r) {
            int cand = dstIsRight ? rows[r].rightLineNum : rows[r].leftLineNum;
            if (cand > 0) {
                prevDstLine = cand;
                break;
            }
        }
        int insertIdx = (std::max)(0, (std::min)((int)dstLines.size(), prevDstLine));
        dstLines.insert(dstLines.begin() + insertIdx, srcBlockLines.begin(), srcBlockLines.end());
    }

    if (dstIsRight) {
        m_doc->rightExists = true;
        m_doc->rightModified = true;
    } else {
        m_doc->leftExists = true;
        m_doc->leftModified = true;
    }

    m_doc->caretRow = startRow;
    m_doc->caretCol = 0;
    RecomputeLiveDiff();
    EnsureCaretVisible();
    if (onDocumentModified) onDocumentModified();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
    return true;
}

bool DiffSplitView::FindTextQuery(const std::wstring& query, bool forward, bool matchCase) {
    if (!m_doc || query.empty() || m_doc->diff.rows.empty()) return false;
    m_searchQuery = query;
    m_searchMatchCase = matchCase;

    int total = (int)m_doc->diff.rows.size();
    int startRow = (m_searchMatchRow >= 0 && m_searchMatchRow < total) ? m_searchMatchRow : m_doc->caretRow;
    int startSide = (m_searchMatchSide == 0 || m_searchMatchSide == 1) ? m_searchMatchSide : m_doc->activeSide;
    int startCol = (m_searchMatchCol >= 0) ? (m_searchMatchCol + (forward ? 1 : 0)) : m_doc->caretCol;

    if (forward) {
        for (int step = 0; step <= total; ++step) {
            int r = (startRow + step) % total;
            const auto& row = m_doc->diff.rows[r];
            for (int s = 0; s < 2; ++s) {
                if (step == 0 && s < startSide) continue;
                const std::wstring& txt = (s == 0) ? row.leftText : row.rightText;
                size_t from = (step == 0 && s == startSide) ? (size_t)(std::max)(0, startCol) : 0;
                size_t pos = FindSubstring(txt, query, from, matchCase);
                if (pos != std::wstring::npos) {
                    m_searchMatchRow = r;
                    m_searchMatchSide = s;
                    m_searchMatchCol = (int)pos;
                    m_doc->activeSide = s;
                    JumpToRow(r);
                    m_doc->caretRow = r;
                    m_doc->caretCol = (int)(pos + query.size());
                    m_doc->anchorRow = r;
                    m_doc->anchorCol = (int)pos;
                    InvalidateRect(m_hwnd, nullptr, FALSE);
                    return true;
                }
            }
        }
    } else {
        for (int step = 0; step <= total; ++step) {
            int r = (startRow - step + total * 2) % total;
            const auto& row = m_doc->diff.rows[r];
            for (int s = 1; s >= 0; --s) {
                if (step == 0 && s > startSide) continue;
                const std::wstring& txt = (s == 0) ? row.leftText : row.rightText;
                size_t limit = (step == 0 && s == startSide) ? (size_t)(std::max)(0, startCol) : txt.size();
                size_t lastFound = std::wstring::npos;
                size_t searchPos = 0;
                while (searchPos < limit) {
                    size_t p = FindSubstring(txt, query, searchPos, matchCase);
                    if (p == std::wstring::npos || p >= limit) break;
                    lastFound = p;
                    searchPos = p + 1;
                }
                if (lastFound != std::wstring::npos) {
                    m_searchMatchRow = r;
                    m_searchMatchSide = s;
                    m_searchMatchCol = (int)lastFound;
                    m_doc->activeSide = s;
                    JumpToRow(r);
                    m_doc->caretRow = r;
                    m_doc->caretCol = (int)(lastFound + query.size());
                    m_doc->anchorRow = r;
                    m_doc->anchorCol = (int)lastFound;
                    InvalidateRect(m_hwnd, nullptr, FALSE);
                    return true;
                }
            }
        }
    }
    return false;
}

void DiffSplitView::ClearSearchHighlight() {
    m_searchQuery.clear();
    m_searchMatchRow = -1;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

int DiffSplitView::VisualXFromCharIndex(const std::wstring& line, int charIdx) const {
    int limit = (std::max)(0, (std::min)((int)line.size(), charIdx));
    int col = 0;
    for (int i = 0; i < limit; ++i) {
        if (line[i] == L'\t') col += kTabWidth - (col % kTabWidth);
        else ++col;
    }
    return col * m_charW;
}

int DiffSplitView::CharIndexFromVisualX(const std::wstring& line, int visX) const {
    if (visX <= 0) return 0;
    int col = 0;
    for (int i = 0; i < (int)line.size(); ++i) {
        int adv = (line[i] == L'\t') ? (kTabWidth - (col % kTabWidth)) : 1;
        int nextX = (col + adv) * m_charW;
        if (visX < nextX - (adv * m_charW) / 2) return i;
        col += adv;
    }
    return (int)line.size();
}

void DiffSplitView::PaintPaneHeader(HDC hdc, const RECT& rc, bool isRight, const ThemeColors& c) {
    HBRUSH hb = CreateSolidBrush(c.bgPanelHeader);
    FillRect(hdc, &rc, hb);
    DeleteObject(hb);

    HPEN pen = CreatePen(PS_SOLID, 1, c.border);
    HPEN oldP = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, rc.left, rc.bottom - 1, nullptr);
    LineTo(hdc, rc.right, rc.bottom - 1);
    SelectObject(hdc, oldP);
    DeleteObject(pen);

    if (!m_doc) return;

    bool exists = isRight ? m_doc->rightExists : m_doc->leftExists;
    bool mod = isRight ? m_doc->rightModified : m_doc->leftModified;
    const FileSource& src = isRight ? m_doc->item.rightSource : m_doc->item.leftSource;
    TextEncoding enc = isRight ? m_doc->rightEncoding : m_doc->leftEncoding;

    SetBkMode(hdc, TRANSPARENT);
    HFONT oldF = (HFONT)SelectObject(hdc, m_uiBoldFont);

    // "[왼쪽]", "[오른쪽]" 문구 제거 -> 캐럿 기준 현재 차이 블록 순서 / 전체 차이 블록 수 표시
    int curBlock = 0, totalBlocks = 0;
    GetCurrentDiffBlockInfo(curBlock, totalBlocks);
    wchar_t blockBuf[48] = {};
    if (mod) {
        swprintf_s(blockBuf, L"%d/%d *", curBlock, totalBlocks);
    } else {
        swprintf_s(blockBuf, L"%d/%d", curBlock, totalBlocks);
    }

    SetTextColor(hdc, (curBlock > 0) ? c.accent : c.textSecondary);
    RECT tagRc = { rc.left + Sc(8), rc.top, rc.left + Sc(66), rc.bottom };
    DrawTextW(hdc, blockBuf, -1, &tagRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    std::wstring rightMeta;
    if (exists) {
        rightMeta = EncodingLabel(enc);
        if (isRight) {
            wchar_t statBuf[64] = {};
            swprintf_s(statBuf, L"  |  +%d  -%d  ~%d",
                m_doc->diff.addedCount, m_doc->diff.deletedCount, m_doc->diff.modifiedCount);
            rightMeta += statBuf;
        }
    } else {
        rightMeta = Tr(L"파일 없음");
    }

    SelectObject(hdc, m_uiFont);
    int metaW = isRight ? Sc(185) : Sc(75);
    RECT metaRc = { (std::max)(rc.left + Sc(72), rc.right - metaW), rc.top, rc.right - Sc(8), rc.bottom };
    SetTextColor(hdc, c.textSecondary);
    DrawTextW(hdc, rightMeta.c_str(), -1, &metaRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    RECT pathRc = { rc.left + Sc(68), rc.top, metaRc.left - Sc(6), rc.bottom };
    SetTextColor(hdc, exists ? c.textPrimary : c.textSecondary);
    std::wstring pathStr = exists
        ? (src.displayPath.empty() ? std::wstring(Tr(L"직접 입력")) : src.displayPath)
        : std::wstring(Tr(L"(해당 경로에 파일 없음)"));
    DrawTextW(hdc, pathStr.c_str(), -1, &pathRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);

    SelectObject(hdc, oldF);
}

void DiffSplitView::PaintPaneBody(HDC hdc, const LayoutMetrics& m, bool isRight, const ThemeColors& c) {
    RECT gutterRc = isRight ? m.rightGutter : m.leftGutter;
    RECT textRc   = isRight ? m.rightText   : m.leftText;

    HBRUSH edBr = CreateSolidBrush(c.bgEditor);
    FillRect(hdc, &textRc, edBr);
    DeleteObject(edBr);

    if (m_showLineNumbers && gutterRc.right > gutterRc.left) {
        HBRUSH gBr = CreateSolidBrush(c.bgPanel);
        FillRect(hdc, &gutterRc, gBr);
        DeleteObject(gBr);

        HPEN gPen = CreatePen(PS_SOLID, 1, c.border);
        HPEN oldP = (HPEN)SelectObject(hdc, gPen);
        MoveToEx(hdc, gutterRc.right - 1, gutterRc.top, nullptr);
        LineTo(hdc, gutterRc.right - 1, gutterRc.bottom);
        SelectObject(hdc, oldP);
        DeleteObject(gPen);
    }

    if (!m_doc) {
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, c.textSecondary);
        HFONT oldF = (HFONT)SelectObject(hdc, m_uiFont);
        DrawTextW(hdc, Tr(L"리스트 패널에서 비교할 파일을 더블클릭하세요."), -1, &textRc,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldF);
        return;
    }

    int scrollY = isRight ? (m_syncScroll ? m_doc->scrollY : m_doc->scrollYRight) : m_doc->scrollY;
    int scrollX = isRight ? (m_syncScroll ? m_doc->scrollX : m_doc->scrollXRight) : m_doc->scrollX;
    int totalRows = (int)m_doc->diff.rows.size();
    bool hasFocus = (GetFocus() == m_hwnd);

    COLORREF padBg = BlendColor(c.bgPanel, c.bgEditor, 150);
    COLORREF modLeftBg = BlendColor(m_colModified, c.bgEditor, 115);
    COLORREF inlineCharBg = (ResolveTheme(m_theme) == AppTheme::Dark) ? RGB(146, 110, 20) : RGB(253, 224, 71);
    COLORREF selBg = (ResolveTheme(m_theme) == AppTheme::Dark) ? RGB(38, 79, 120) : RGB(173, 214, 255);
    COLORREF searchBg = (ResolveTheme(m_theme) == AppTheme::Dark) ? RGB(140, 105, 25) : RGB(254, 240, 138);

    HRGN clipText = CreateRectRgnIndirect(&textRc);
    HRGN clipGutter = m_showLineNumbers ? CreateRectRgnIndirect(&gutterRc) : nullptr;

    HFONT oldFont = (HFONT)SelectObject(hdc, m_codeFont);
    SetBkMode(hdc, TRANSPARENT);

    for (int vis = 0; vis <= m.visibleRows; ++vis) {
        int r = scrollY + vis;
        if (r < 0 || r >= totalRows) break;
        int yTop = textRc.top + vis * m.rowH;
        int yBot = yTop + m.rowH;
        if (yTop >= textRc.bottom) break;

        const DiffAlignedRow& row = m_doc->diff.rows[r];
        int lineNum = isRight ? row.rightLineNum : row.leftLineNum;
        const std::wstring& rawText = isRight ? row.rightText : row.leftText;

        // Determine row background color
        COLORREF rowBg = c.bgEditor;
        bool isPad = (lineNum < 0);
        if (row.kind == DiffRowKind::Added) {
            rowBg = isRight ? m_colAdded : padBg;
        } else if (row.kind == DiffRowKind::Deleted) {
            rowBg = isRight ? BlendColor(m_colDeleted, c.bgEditor, 65) : m_colDeleted;
        } else if (row.kind == DiffRowKind::Modified) {
            rowBg = isRight ? m_colModified : modLeftBg;
        } else if (isPad) {
            rowBg = padBg;
        }

        // Paint row background
        SelectClipRgn(hdc, clipText);
        RECT rowTextRect = { textRc.left, yTop, textRc.right, yBot };
        if (rowBg != c.bgEditor) {
            HBRUSH rb = CreateSolidBrush(rowBg);
            FillRect(hdc, &rowTextRect, rb);
            DeleteObject(rb);
        }

        // Inline character-level highlight (노란색 계열 배경 강조)
        if (!isPad && row.kind == DiffRowKind::Modified) {
            const auto& spans = isRight ? row.rightChangedSpans : row.leftChangedSpans;
            if (!spans.empty()) {
                HBRUSH charBr = CreateSolidBrush(inlineCharBg);
                for (const auto& sp : spans) {
                    if (sp.length <= 0) continue;
                    int sx = textRc.left + Sc(6) + VisualXFromCharIndex(rawText, sp.start) - scrollX * m_charW;
                    int ex = textRc.left + Sc(6) + VisualXFromCharIndex(rawText, sp.start + sp.length) - scrollX * m_charW;
                    RECT cRc = { (std::max)(textRc.left, (long)sx), yTop + 1, (std::min)(textRc.right, (long)ex), yBot - 1 };
                    if (cRc.right > cRc.left) {
                        FillRect(hdc, &cRc, charBr);
                    }
                }
                DeleteObject(charBr);
            }
        }

        // Subtle diagonal hatch on alignment padding rows
        if (isPad) {
            HPEN hatchPen = CreatePen(PS_SOLID, 1, BlendColor(c.border, rowBg, 90));
            HPEN oldHP = (HPEN)SelectObject(hdc, hatchPen);
            for (int hx = textRc.left - m.rowH; hx < textRc.right; hx += Sc(10)) {
                MoveToEx(hdc, hx, yBot - 1, nullptr);
                LineTo(hdc, hx + m.rowH, yTop);
            }
            SelectObject(hdc, oldHP);
            DeleteObject(hatchPen);
        }

        // Active line outline if caret is on this row and side
        int sideIdx = isRight ? 1 : 0;
        if (m_doc->activeSide == sideIdx && m_doc->caretRow == r && !isPad) {
            HPEN curPen = CreatePen(PS_SOLID, 1, BlendColor(c.accent, rowBg, 110));
            HPEN oldCP = (HPEN)SelectObject(hdc, curPen);
            HBRUSH oldCB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, textRc.left, yTop, textRc.right, yBot);
            SelectObject(hdc, oldCB);
            SelectObject(hdc, oldCP);
            DeleteObject(curPen);
        }

        // Selection highlight on active side
        if (!isPad && m_doc->activeSide == sideIdx && HasSelection()) {
            int r1 = m_doc->anchorRow, c1 = m_doc->anchorCol;
            int r2 = m_doc->caretRow,  c2 = m_doc->caretCol;
            if (r1 > r2 || (r1 == r2 && c1 > c2)) {
                std::swap(r1, r2);
                std::swap(c1, c2);
            }
            if (r >= r1 && r <= r2) {
                int sCol = (r == r1) ? c1 : 0;
                int eCol = (r == r2) ? c2 : (int)rawText.size();
                if (eCol > sCol) {
                    int sx = textRc.left + Sc(6) + VisualXFromCharIndex(rawText, sCol) - scrollX * m_charW;
                    int ex = textRc.left + Sc(6) + VisualXFromCharIndex(rawText, eCol) - scrollX * m_charW;
                    RECT sRc = { (std::max)(textRc.left, (long)sx), yTop, (std::min)(textRc.right, (long)ex), yBot };
                    if (sRc.right > sRc.left) {
                        HBRUSH sb = CreateSolidBrush(selBg);
                        FillRect(hdc, &sRc, sb);
                        DeleteObject(sb);
                    }
                }
            }
        }

        // Search match highlight
        if (!isPad && !m_searchQuery.empty()) {
            size_t pos = 0;
            while ((pos = FindSubstring(rawText, m_searchQuery, pos, m_searchMatchCase)) != std::wstring::npos) {
                int sx = textRc.left + Sc(6) + VisualXFromCharIndex(rawText, (int)pos) - scrollX * m_charW;
                int ex = textRc.left + Sc(6) + VisualXFromCharIndex(rawText, (int)(pos + m_searchQuery.size())) - scrollX * m_charW;
                RECT hRc = { (std::max)(textRc.left, (long)sx), yTop + 1, (std::min)(textRc.right, (long)ex), yBot - 1 };
                if (hRc.right > hRc.left) {
                    HBRUSH hb = CreateSolidBrush(searchBg);
                    FillRect(hdc, &hRc, hb);
                    DeleteObject(hb);
                }
                pos += (std::max<size_t>)(1, m_searchQuery.size());
            }
        }

        // Draw line text
        if (!isPad && !rawText.empty()) {
            std::wstring expanded = ExpandTabs(rawText);
            SetTextColor(hdc, c.textPrimary);
            int drawX = textRc.left + Sc(6) - scrollX * m_charW;
            int drawY = yTop + (m.rowH - m_lineH) / 2 + Sc(1);
            TextOutW(hdc, drawX, drawY, expanded.c_str(), (int)expanded.size());
        }

        // Draw caret
        if (!isPad && hasFocus && m_doc->activeSide == sideIdx && m_doc->caretRow == r) {
            int cx = textRc.left + Sc(6) + VisualXFromCharIndex(rawText, m_doc->caretCol) - scrollX * m_charW;
            if (cx >= textRc.left && cx < textRc.right) {
                HPEN caretPen = CreatePen(PS_SOLID, (std::max)(1, Sc(2)), c.textPrimary);
                HPEN oldKP = (HPEN)SelectObject(hdc, caretPen);
                MoveToEx(hdc, cx, yTop + Sc(2), nullptr);
                LineTo(hdc, cx, yBot - Sc(2));
                SelectObject(hdc, oldKP);
                DeleteObject(caretPen);
            }
        }

        // Draw line number in gutter
        if (m_showLineNumbers && clipGutter) {
            SelectClipRgn(hdc, clipGutter);
            if (rowBg != c.bgEditor && !isPad) {
                RECT gRowRc = { gutterRc.left, yTop, gutterRc.right - 1, yBot };
                HBRUSH gb = CreateSolidBrush(BlendColor(rowBg, c.bgPanel, 130));
                FillRect(hdc, &gRowRc, gb);
                DeleteObject(gb);
            }
            if (lineNum > 0) {
                wchar_t numBuf[24] = {};
                swprintf_s(numBuf, L"%d", lineNum);
                SetTextColor(hdc, c.textSecondary);
                RECT numRc = { gutterRc.left + Sc(4), yTop, gutterRc.right - Sc(6), yBot };
                DrawTextW(hdc, numBuf, -1, &numRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }

    SelectClipRgn(hdc, nullptr);
    SelectObject(hdc, oldFont);
    if (clipText) DeleteObject(clipText);
    if (clipGutter) DeleteObject(clipGutter);
}

void DiffSplitView::Paint(HDC hdc) {
    LayoutMetrics m = ComputeMetrics();
    int w = m.client.right - m.client.left;
    int h = m.client.bottom - m.client.top;
    if (w <= 0 || h <= 0) return;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    ThemeColors c = GetThemeColors(m_theme);
    HBRUSH bg = CreateSolidBrush(c.bgEditor);
    FillRect(memDC, &m.client, bg);
    DeleteObject(bg);

    PaintPaneHeader(memDC, m.leftHeader, false, c);
    PaintPaneHeader(memDC, m.rightHeader, true, c);

    PaintPaneBody(memDC, m, false, c);
    PaintPaneBody(memDC, m, true, c);

    // Center splitter line
    HPEN divPen = CreatePen(PS_SOLID, 1, c.border);
    HPEN oldP = (HPEN)SelectObject(memDC, divPen);
    MoveToEx(memDC, m.midX, 0, nullptr);
    LineTo(memDC, m.midX, h);
    SelectObject(memDC, oldP);
    DeleteObject(divPen);

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

void DiffSplitView::HitTestPoint(POINT pt, int& outSide, int& outRow, int& outCol) const {
    LayoutMetrics m = ComputeMetrics();
    outSide = (pt.x > m.midX) ? 1 : 0;
    if (!m_doc || m_doc->diff.rows.empty()) {
        outRow = 0;
        outCol = 0;
        return;
    }
    int scrollY = (outSide == 1) ? (m_syncScroll ? m_doc->scrollY : m_doc->scrollYRight) : m_doc->scrollY;
    int scrollX = (outSide == 1) ? (m_syncScroll ? m_doc->scrollX : m_doc->scrollXRight) : m_doc->scrollX;
    int visRow = (std::max)(0, (int)((pt.y - m.headerH) / m.rowH));
    outRow = (std::max)(0, (std::min)((int)m_doc->diff.rows.size() - 1, scrollY + visRow));

    RECT textRc = (outSide == 1) ? m.rightText : m.leftText;
    int visX = (int)(pt.x - (textRc.left + Sc(6))) + scrollX * m_charW;
    const auto& row = m_doc->diff.rows[outRow];
    const std::wstring& txt = (outSide == 1) ? row.rightText : row.leftText;
    outCol = CharIndexFromVisualX(txt, visX);
}

bool DiffSplitView::HasSelection() const {
    if (!m_doc) return false;
    return (m_doc->anchorRow != m_doc->caretRow) || (m_doc->anchorCol != m_doc->caretCol);
}

void DiffSplitView::EnsureCaretVisible() {
    if (!m_doc || m_doc->diff.rows.empty()) return;
    LayoutMetrics m = ComputeMetrics();
    int total = (int)m_doc->diff.rows.size();
    m_doc->caretRow = (std::max)(0, (std::min)(total - 1, m_doc->caretRow));
    int& sy = (m_doc->activeSide == 1 && !m_syncScroll) ? m_doc->scrollYRight : m_doc->scrollY;
    if (m_doc->caretRow < sy) sy = m_doc->caretRow;
    else if (m_doc->caretRow >= sy + m.visibleRows) sy = m_doc->caretRow - m.visibleRows + 1;
    if (m_syncScroll) m_doc->scrollYRight = m_doc->scrollY;

    int caretVisualCol = VisualXFromCharIndex(
        m_doc->activeSide == 1
            ? m_doc->diff.rows[m_doc->caretRow].rightText
            : m_doc->diff.rows[m_doc->caretRow].leftText,
        m_doc->caretCol) / m_charW;
    RECT textRc = m_doc->activeSide == 1 ? m.rightText : m.leftText;
    int visibleCols = (std::max)(1, (int)(textRc.right - textRc.left - Sc(6)) / m_charW);
    int& sx = (m_doc->activeSide == 1 && !m_syncScroll) ? m_doc->scrollXRight : m_doc->scrollX;
    if (caretVisualCol < sx) sx = caretVisualCol;
    else if (caretVisualCol >= sx + visibleCols) sx = caretVisualCol - visibleCols + 1;
    if (m_syncScroll) m_doc->scrollXRight = m_doc->scrollX;
    RefreshScrollbars();
}

void DiffSplitView::PushUndo() {
    if (!m_doc) return;
    UndoSnapshot snap;
    snap.leftLines = m_doc->leftLines;
    snap.rightLines = m_doc->rightLines;
    snap.leftModified = m_doc->leftModified;
    snap.rightModified = m_doc->rightModified;
    m_doc->undoStack.push_back(std::move(snap));
    if (m_doc->undoStack.size() > 64) {
        m_doc->undoStack.erase(m_doc->undoStack.begin());
    }
}

void DiffSplitView::PerformUndo() {
    if (!m_doc || m_doc->undoStack.empty()) return;
    UndoSnapshot snap = std::move(m_doc->undoStack.back());
    m_doc->undoStack.pop_back();
    m_doc->leftLines = std::move(snap.leftLines);
    m_doc->rightLines = std::move(snap.rightLines);
    m_doc->leftModified = snap.leftModified;
    m_doc->rightModified = snap.rightModified;
    RecomputeLiveDiff();
    if (onDocumentModified) onDocumentModified();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

void DiffSplitView::RecomputeLiveDiff() {
    if (!m_doc) return;
    int prevRow = m_doc->caretRow;
    int prevCol = m_doc->caretCol;
    m_doc->diff = ComputeSideBySideDiff(
        m_doc->leftLines, m_doc->rightLines,
        m_doc->rightExists, m_doc->leftExists,
        m_ignoreCase, m_ignoreWhitespace);
    if (m_doc->diff.rows.empty()) {
        m_doc->caretRow = 0;
        m_doc->caretCol = 0;
    } else {
        m_doc->caretRow = (std::max)(0, (std::min)((int)m_doc->diff.rows.size() - 1, prevRow));
        const auto& row = m_doc->diff.rows[m_doc->caretRow];
        const std::wstring& txt = (m_doc->activeSide == 1) ? row.rightText : row.leftText;
        m_doc->caretCol = (std::max)(0, (std::min)((int)txt.size(), prevCol));
    }
    m_doc->anchorRow = m_doc->caretRow;
    m_doc->anchorCol = m_doc->caretCol;
    RefreshScrollbars();
}

int DiffSplitView::ResolveEditableLineIndex(bool isRight, int rowIdx, bool createIfMissing) {
    if (!m_doc) return -1;
    bool exists = isRight ? m_doc->rightExists : m_doc->leftExists;
    auto& lines = isRight ? m_doc->rightLines : m_doc->leftLines;
    if (!exists && !createIfMissing) return -1;
    if (!exists && createIfMissing) {
        if (isRight) m_doc->rightExists = true;
        else m_doc->leftExists = true;
        if (lines.empty()) lines.push_back(L"");
    }
    if (m_doc->diff.rows.empty()) {
        if (lines.empty()) lines.push_back(L"");
        return 0;
    }
    rowIdx = (std::max)(0, (std::min)((int)m_doc->diff.rows.size() - 1, rowIdx));
    int ln = isRight ? m_doc->diff.rows[rowIdx].rightLineNum : m_doc->diff.rows[rowIdx].leftLineNum;
    if (ln > 0 && ln <= (int)lines.size()) return ln - 1;

    // On an alignment padding row: find nearest preceding real line and insert a blank line after it
    int prevRealLine = 0;
    for (int r = rowIdx - 1; r >= 0; --r) {
        int cand = isRight ? m_doc->diff.rows[r].rightLineNum : m_doc->diff.rows[r].leftLineNum;
        if (cand > 0) { prevRealLine = cand; break; }
    }
    if (!createIfMissing) return -1;
    int insertIdx = (std::max)(0, (std::min)((int)lines.size(), prevRealLine));
    lines.insert(lines.begin() + insertIdx, L"");
    m_doc->caretCol = 0;
    return insertIdx;
}

void DiffSplitView::DeleteSelectionIfAny() {
    if (!m_doc || !HasSelection()) return;
    bool isRight = (m_doc->activeSide == 1);
    auto& lines = isRight ? m_doc->rightLines : m_doc->leftLines;
    int r1 = m_doc->anchorRow, c1 = m_doc->anchorCol;
    int r2 = m_doc->caretRow,  c2 = m_doc->caretCol;
    if (r1 > r2 || (r1 == r2 && c1 > c2)) {
        std::swap(r1, r2);
        std::swap(c1, c2);
    }
    int l1 = ResolveEditableLineIndex(isRight, r1, false);
    int l2 = ResolveEditableLineIndex(isRight, r2, false);
    if (l1 < 0 || l2 < 0 || l1 >= (int)lines.size() || l2 >= (int)lines.size()) return;

    c1 = (std::max)(0, (std::min)((int)lines[l1].size(), c1));
    c2 = (std::max)(0, (std::min)((int)lines[l2].size(), c2));
    if (l1 == l2) {
        lines[l1].erase(c1, c2 - c1);
    } else {
        std::wstring merged = lines[l1].substr(0, c1) + lines[l2].substr(c2);
        lines[l1] = merged;
        lines.erase(lines.begin() + l1 + 1, lines.begin() + l2 + 1);
    }
    if (isRight) m_doc->rightModified = true;
    else m_doc->leftModified = true;
    m_doc->caretRow = r1;
    m_doc->caretCol = c1;
    m_doc->anchorRow = r1;
    m_doc->anchorCol = c1;
}

void DiffSplitView::InsertTextAtCaret(const std::wstring& text) {
    if (!m_doc || text.empty()) return;
    bool isRight = (m_doc->activeSide == 1);
    PushUndo();
    if (HasSelection()) DeleteSelectionIfAny();
    int lineIdx = ResolveEditableLineIndex(isRight, m_doc->caretRow, true);
    auto& lines = isRight ? m_doc->rightLines : m_doc->leftLines;
    if (lineIdx < 0 || lineIdx >= (int)lines.size()) return;

    int col = (std::max)(0, (std::min)((int)lines[lineIdx].size(), m_doc->caretCol));
    lines[lineIdx].insert(col, text);
    m_doc->caretCol = col + (int)text.size();
    m_doc->anchorRow = m_doc->caretRow;
    m_doc->anchorCol = m_doc->caretCol;
    if (isRight) m_doc->rightModified = true;
    else m_doc->leftModified = true;

    RecomputeLiveDiff();
    EnsureCaretVisible();
    if (onDocumentModified) onDocumentModified();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

void DiffSplitView::HandleBackspace() {
    if (!m_doc) return;
    bool isRight = (m_doc->activeSide == 1);
    auto& lines = isRight ? m_doc->rightLines : m_doc->leftLines;
    PushUndo();
    if (HasSelection()) {
        DeleteSelectionIfAny();
        RecomputeLiveDiff();
        if (onDocumentModified) onDocumentModified();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
        return;
    }
    int lineIdx = ResolveEditableLineIndex(isRight, m_doc->caretRow, false);
    if (lineIdx < 0 || lineIdx >= (int)lines.size()) return;
    int col = (std::max)(0, (std::min)((int)lines[lineIdx].size(), m_doc->caretCol));
    if (col > 0) {
        lines[lineIdx].erase(col - 1, 1);
        m_doc->caretCol = col - 1;
    } else if (lineIdx > 0) {
        int prevLen = (int)lines[lineIdx - 1].size();
        lines[lineIdx - 1] += lines[lineIdx];
        lines.erase(lines.begin() + lineIdx);
        m_doc->caretRow = (std::max)(0, m_doc->caretRow - 1);
        m_doc->caretCol = prevLen;
    } else {
        return;
    }
    m_doc->anchorRow = m_doc->caretRow;
    m_doc->anchorCol = m_doc->caretCol;
    if (isRight) m_doc->rightModified = true;
    else m_doc->leftModified = true;
    RecomputeLiveDiff();
    EnsureCaretVisible();
    if (onDocumentModified) onDocumentModified();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

void DiffSplitView::HandleDelete() {
    if (!m_doc) return;
    bool isRight = (m_doc->activeSide == 1);
    auto& lines = isRight ? m_doc->rightLines : m_doc->leftLines;
    PushUndo();
    if (HasSelection()) {
        DeleteSelectionIfAny();
        RecomputeLiveDiff();
        if (onDocumentModified) onDocumentModified();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
        return;
    }
    int lineIdx = ResolveEditableLineIndex(isRight, m_doc->caretRow, false);
    if (lineIdx < 0 || lineIdx >= (int)lines.size()) return;
    int col = (std::max)(0, (std::min)((int)lines[lineIdx].size(), m_doc->caretCol));
    if (col < (int)lines[lineIdx].size()) {
        lines[lineIdx].erase(col, 1);
    } else if (lineIdx + 1 < (int)lines.size()) {
        lines[lineIdx] += lines[lineIdx + 1];
        lines.erase(lines.begin() + lineIdx + 1);
    } else {
        return;
    }
    m_doc->anchorRow = m_doc->caretRow;
    m_doc->anchorCol = m_doc->caretCol;
    if (isRight) m_doc->rightModified = true;
    else m_doc->leftModified = true;
    RecomputeLiveDiff();
    if (onDocumentModified) onDocumentModified();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

void DiffSplitView::HandleEnter() {
    if (!m_doc) return;
    bool isRight = (m_doc->activeSide == 1);
    PushUndo();
    if (HasSelection()) DeleteSelectionIfAny();
    int lineIdx = ResolveEditableLineIndex(isRight, m_doc->caretRow, true);
    auto& lines = isRight ? m_doc->rightLines : m_doc->leftLines;
    if (lineIdx < 0 || lineIdx >= (int)lines.size()) return;
    int col = (std::max)(0, (std::min)((int)lines[lineIdx].size(), m_doc->caretCol));
    std::wstring tail = lines[lineIdx].substr(col);
    lines[lineIdx].erase(col);
    lines.insert(lines.begin() + lineIdx + 1, tail);
    m_doc->caretRow += 1;
    m_doc->caretCol = 0;
    m_doc->anchorRow = m_doc->caretRow;
    m_doc->anchorCol = 0;
    if (isRight) m_doc->rightModified = true;
    else m_doc->leftModified = true;
    RecomputeLiveDiff();
    EnsureCaretVisible();
    if (onDocumentModified) onDocumentModified();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

void DiffSplitView::CopySelectionToClipboard() {
    if (!m_doc || m_doc->diff.rows.empty()) return;
    bool isRight = (m_doc->activeSide == 1);
    std::wstring out;
    if (!HasSelection()) {
        int r = (std::max)(0, (std::min)((int)m_doc->diff.rows.size() - 1, m_doc->caretRow));
        out = isRight ? m_doc->diff.rows[r].rightText : m_doc->diff.rows[r].leftText;
        out += L"\r\n";
    } else {
        int r1 = m_doc->anchorRow, c1 = m_doc->anchorCol;
        int r2 = m_doc->caretRow,  c2 = m_doc->caretCol;
        if (r1 > r2 || (r1 == r2 && c1 > c2)) { std::swap(r1, r2); std::swap(c1, c2); }
        r1 = (std::max)(0, (std::min)((int)m_doc->diff.rows.size() - 1, r1));
        r2 = (std::max)(0, (std::min)((int)m_doc->diff.rows.size() - 1, r2));
        for (int r = r1; r <= r2; ++r) {
            const auto& row = m_doc->diff.rows[r];
            int ln = isRight ? row.rightLineNum : row.leftLineNum;
            if (ln < 0) continue;
            const std::wstring& txt = isRight ? row.rightText : row.leftText;
            int s = (r == r1) ? (std::max)(0, (std::min)((int)txt.size(), c1)) : 0;
            int e = (r == r2) ? (std::max)(0, (std::min)((int)txt.size(), c2)) : (int)txt.size();
            if (!out.empty()) out += L"\r\n";
            if (e > s) out += txt.substr(s, e - s);
        }
    }
    if (out.empty() || !OpenClipboard(m_hwnd)) return;
    EmptyClipboard();
    size_t bytes = (out.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* ptr = GlobalLock(hMem);
        if (ptr) {
            memcpy(ptr, out.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
}

void DiffSplitView::PasteFromClipboard() {
    if (!m_doc || !IsClipboardFormatAvailable(CF_UNICODETEXT)) return;
    if (!OpenClipboard(m_hwnd)) return;
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    std::wstring text;
    if (hData) {
        const wchar_t* wstr = static_cast<const wchar_t*>(GlobalLock(hData));
        if (wstr) {
            text = wstr;
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();
    if (text.empty()) return;

    bool isRight = (m_doc->activeSide == 1);
    PushUndo();
    if (HasSelection()) DeleteSelectionIfAny();
    int lineIdx = ResolveEditableLineIndex(isRight, m_doc->caretRow, true);
    auto& lines = isRight ? m_doc->rightLines : m_doc->leftLines;
    if (lineIdx < 0 || lineIdx >= (int)lines.size()) return;

    int col = (std::max)(0, (std::min)((int)lines[lineIdx].size(), m_doc->caretCol));
    std::wstring prefix = lines[lineIdx].substr(0, col);
    std::wstring suffix = lines[lineIdx].substr(col);

    std::vector<std::wstring> chunks;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == L'\r') {
            chunks.push_back(text.substr(start, i - start));
            if (i + 1 < text.size() && text[i + 1] == L'\n') ++i;
            start = i + 1;
        } else if (text[i] == L'\n') {
            chunks.push_back(text.substr(start, i - start));
            start = i + 1;
        }
    }
    chunks.push_back(text.substr(start));

    if (chunks.size() == 1) {
        lines[lineIdx] = prefix + chunks[0] + suffix;
        m_doc->caretCol = (int)(prefix.size() + chunks[0].size());
    } else {
        lines[lineIdx] = prefix + chunks[0];
        for (size_t k = 1; k + 1 < chunks.size(); ++k) {
            lines.insert(lines.begin() + lineIdx + (int)k, chunks[k]);
        }
        lines.insert(lines.begin() + lineIdx + (int)chunks.size() - 1, chunks.back() + suffix);
        m_doc->caretRow += (int)chunks.size() - 1;
        m_doc->caretCol = (int)chunks.back().size();
    }
    m_doc->anchorRow = m_doc->caretRow;
    m_doc->anchorCol = m_doc->caretCol;
    if (isRight) m_doc->rightModified = true;
    else m_doc->leftModified = true;
    RecomputeLiveDiff();
    EnsureCaretVisible();
    if (onDocumentModified) onDocumentModified();
    InvalidateRect(m_hwnd, nullptr, FALSE);
    NotifyViewChanged();
}

LRESULT CALLBACK DiffSplitView::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    DiffSplitView* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<DiffSplitView*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<DiffSplitView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT DiffSplitView::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(m_hwnd, &ps);
        Paint(hdc);
        EndPaint(m_hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
        LayoutChildScrollbars();
        RefreshScrollbars();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
        return 0;
    case WM_MOUSEWHEEL: {
        if (!m_doc) return 0;
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        int lines = -(delta / WHEEL_DELTA) * 3;
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(m_hwnd, &pt);
        LayoutMetrics m = ComputeMetrics();
        bool rightPane = (pt.x > m.midX);
        if (m_syncScroll) {
            m_doc->scrollY += lines;
            m_doc->scrollYRight = m_doc->scrollY;
        } else if (rightPane) {
            m_doc->scrollYRight += lines;
        } else {
            m_doc->scrollY += lines;
        }
        RefreshScrollbars();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
        return 0;
    }
    case WM_MOUSEHWHEEL: {
        if (!m_doc) return 0;
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        int cols = (delta / WHEEL_DELTA) * 4;
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(m_hwnd, &pt);
        LayoutMetrics m = ComputeMetrics();
        if (pt.x > m.midX && !m_syncScroll) {
            m_doc->scrollXRight = (std::max)(0, m_doc->scrollXRight + cols);
        } else {
            m_doc->scrollX = (std::max)(0, m_doc->scrollX + cols);
            if (m_syncScroll) m_doc->scrollXRight = m_doc->scrollX;
        }
        RefreshScrollbars();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        SetFocus(m_hwnd);
        if (!m_doc) return 0;
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        LayoutMetrics m = ComputeMetrics();
        if (pt.y < m.headerH) return 0;
        int side = 0, row = 0, col = 0;
        HitTestPoint(pt, side, row, col);
        m_doc->activeSide = side;
        m_doc->caretRow = row;
        m_doc->caretCol = col;
        if (!(GetKeyState(VK_SHIFT) & 0x8000)) {
            m_doc->anchorRow = row;
            m_doc->anchorCol = col;
        }
        m_selecting = true;
        SetCapture(m_hwnd);
        InvalidateRect(m_hwnd, nullptr, FALSE);
        NotifyViewChanged();
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (m_selecting && m_doc) {
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            int side = 0, row = 0, col = 0;
            HitTestPoint(pt, side, row, col);
            m_doc->caretRow = row;
            m_doc->caretCol = col;
            InvalidateRect(m_hwnd, nullptr, FALSE);
            NotifyViewChanged();
            return 0;
        }
        break;
    }
    case WM_LBUTTONUP: {
        if (m_selecting) {
            m_selecting = false;
            ReleaseCapture();
            return 0;
        }
        break;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTALLKEYS | DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_KEYDOWN: {
        if (!m_doc || m_doc->diff.rows.empty()) return 0;
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        LayoutMetrics m = ComputeMetrics();
        int total = (int)m_doc->diff.rows.size();

        if (ctrl && wp == 'C') { CopySelectionToClipboard(); return 0; }
        if (ctrl && wp == 'V') { PasteFromClipboard(); return 0; }
        if (ctrl && wp == 'Z') { PerformUndo(); return 0; }
        if (ctrl && wp == 'A') {
            m_doc->anchorRow = 0;
            m_doc->anchorCol = 0;
            m_doc->caretRow = total - 1;
            const auto& last = m_doc->diff.rows[total - 1];
            m_doc->caretCol = (int)((m_doc->activeSide == 1) ? last.rightText.size() : last.leftText.size());
            InvalidateRect(m_hwnd, nullptr, FALSE);
            NotifyViewChanged();
            return 0;
        }

        auto updateAnchor = [&]() {
            if (!shift) {
                m_doc->anchorRow = m_doc->caretRow;
                m_doc->anchorCol = m_doc->caretCol;
            }
        };

        if (wp == VK_UP) {
            m_doc->caretRow = (std::max)(0, m_doc->caretRow - 1);
            updateAnchor();
            EnsureCaretVisible();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            NotifyViewChanged();
            return 0;
        }
        if (wp == VK_DOWN) {
            m_doc->caretRow = (std::min)(total - 1, m_doc->caretRow + 1);
            updateAnchor();
            EnsureCaretVisible();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            NotifyViewChanged();
            return 0;
        }
        if (wp == VK_PRIOR) {
            m_doc->caretRow = (std::max)(0, m_doc->caretRow - m.visibleRows);
            updateAnchor();
            EnsureCaretVisible();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            NotifyViewChanged();
            return 0;
        }
        if (wp == VK_NEXT) {
            m_doc->caretRow = (std::min)(total - 1, m_doc->caretRow + m.visibleRows);
            updateAnchor();
            EnsureCaretVisible();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            NotifyViewChanged();
            return 0;
        }
        if (wp == VK_LEFT) {
            if (m_doc->caretCol > 0) --m_doc->caretCol;
            updateAnchor();
            EnsureCaretVisible();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            return 0;
        }
        if (wp == VK_RIGHT) {
            const auto& row = m_doc->diff.rows[m_doc->caretRow];
            int maxC = (int)((m_doc->activeSide == 1) ? row.rightText.size() : row.leftText.size());
            if (m_doc->caretCol < maxC) ++m_doc->caretCol;
            updateAnchor();
            EnsureCaretVisible();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            return 0;
        }
        if (wp == VK_HOME) {
            m_doc->caretCol = 0;
            if (ctrl) m_doc->caretRow = 0;
            updateAnchor();
            EnsureCaretVisible();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            NotifyViewChanged();
            return 0;
        }
        if (wp == VK_END) {
            if (ctrl) m_doc->caretRow = total - 1;
            const auto& row = m_doc->diff.rows[m_doc->caretRow];
            m_doc->caretCol = (int)((m_doc->activeSide == 1) ? row.rightText.size() : row.leftText.size());
            updateAnchor();
            EnsureCaretVisible();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            NotifyViewChanged();
            return 0;
        }
        if (wp == VK_BACK)   { HandleBackspace(); return 0; }
        if (wp == VK_DELETE) { HandleDelete(); return 0; }
        if (wp == VK_RETURN) { HandleEnter(); return 0; }
        if (wp == VK_TAB)    { InsertTextAtCaret(L"    "); return 0; }
        break;
    }
    case WM_CHAR: {
        wchar_t ch = (wchar_t)wp;
        if (ch >= 32 && ch != 127) {
            InsertTextAtCaret(std::wstring(1, ch));
            return 0;
        }
        break;
    }
    case WM_DESTROY:
        if (m_codeFont) { DeleteObject(m_codeFont); m_codeFont = nullptr; }
        if (m_uiFont) { DeleteObject(m_uiFont); m_uiFont = nullptr; }
        if (m_uiBoldFont) { DeleteObject(m_uiBoldFont); m_uiBoldFont = nullptr; }
        return 0;
    }
    return DefWindowProcW(m_hwnd, msg, wp, lp);
}
