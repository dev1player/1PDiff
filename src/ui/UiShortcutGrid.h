#pragma once
// 단축키 편집 격자: [기능 이름] [단축키 1] [단축키 2]
//  - 칸을 클릭하면 "키 입력..." 상태가 되어 다음 키 조합을 받는다 (Backspace=비우기, Esc=취소)
//  - 이미 다른 칸에 있는 조합을 입력하면 그 칸을 비우고, 바뀐 두 칸을 빨간색으로 표시한다
//  - 세로 스크롤바 포함. 데이터(rows)는 호출하는 쪽이 소유하며 편집 결과가 바로 반영된다
//    (취소를 지원하려면 복사본을 넘기고, 저장할 때만 되돌려 쓴다)
#include <windows.h>
#include <string>
#include <vector>
#include "UiTheme.h"
#include "UiKeyChord.h"
#include "UiFlatControls.h"

struct UiShortcutRow {
    std::wstring name;
    KeyChord key1;
    KeyChord key2;
};

class UiShortcutGrid {
public:
    // x, y, w, h: 부모 클라이언트 기준 장치 픽셀. 오른쪽 끝에 스크롤바 폭만큼 들어간다.
    bool Create(HWND parent, int x, int y, int w, int h, HFONT font);
    void SetRows(std::vector<UiShortcutRow>* rows);
    void SetTheme(AppTheme theme);
    void SetVisible(bool visible);
    void Refresh() { if (m_hwnd) InvalidateRect(m_hwnd, nullptr, TRUE); }   // 이름 등 표시만 다시 그리기
    void ResetState();                    // 충돌 표시 / 편집 상태 / 스크롤 초기화
    bool IsCapturing() const { return m_editRow >= 0; }
    bool HandleKey(UINT vk);              // 캡처 중에 키가 들어오면 호출. 처리했으면 true
    HWND GetHwnd() const { return m_hwnd; }

private:
    struct Conflict { bool red1 = false; bool red2 = false; };

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);
    void Paint(HDC hdc);
    void ApplyCapturedKey(UINT mods, UINT vk);
    void SyncScrollbar();
    void EndEdit();

    HWND m_hwnd = nullptr;
    HWND m_parent = nullptr;
    HFONT m_font = nullptr;
    AppTheme m_theme = AppTheme::Light;
    FlatScrollbar m_scroll;
    std::vector<UiShortcutRow>* m_rows = nullptr;
    std::vector<Conflict> m_conflicts;
    int m_editRow = -1;
    int m_editSlot = -1;   // 0 = key1, 1 = key2
    int m_scrollY = 0;
    bool m_visible = false;
};
