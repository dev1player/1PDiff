#pragma once
// 재사용 가능한 모달 대화상자 기반 클래스.
//  - 창 클래스 등록, 폰트/브러시 수명, 더블 버퍼 그리기, 모달 메시지 루프, Esc 처리,
//    DPI(Sc) 적용 크기 계산을 한곳에서 맡는다.
//  - 제목 표시줄은 직접 그리지 않고 윈도우 기본(다크 모드면 다크 타이틀바)을 쓴다.
//    플랫 디자인은 본문(버튼/체크박스/입력칸 등)에만 적용된다.
//  - 이 프로젝트의 앱 코드(Settings, MainWindow 등)에 의존하지 않는다. UiTheme.h 만 필요.
//
// 사용법:
//   class MyDialog : public UiDialog {
//   public:
//       int Show(HWND parent, AppTheme theme) {
//           SetTitle(L"제목"); SetTheme(theme); SetContentSize(Sc(400), Sc(200));
//           return RunModal(parent);          // EndModal(값) 으로 닫으면 그 값이 반환된다
//       }
//   protected:
//       void OnCreateControls() override { AddButton(IDOK, L"확인", Sc(300), Sc(150), Sc(80), Sc(28)); }
//       bool OnMessage(UINT m, WPARAM w, LPARAM l, LRESULT& r) override {
//           if (m == WM_COMMAND && LOWORD(w) == IDOK) { EndModal(IDOK); r = 0; return true; }
//           return false;
//       }
//   };
#include <windows.h>
#include <string>
#include "UiTheme.h"

class UiDialog {
public:
    virtual ~UiDialog() = default;
    HWND GetHwnd() const { return m_hwnd; }

protected:
    UiDialog() = default;

    // ---- RunModal 호출 전에 설정 ----
    void SetTitle(const std::wstring& title) { m_title = title; }
    void SetTheme(AppTheme theme) { m_theme = theme; }
    // 콘텐츠(클라이언트 영역) 크기. 장치 픽셀 단위이므로 호출하는 쪽에서 Sc() 를 적용해서 넘긴다.
    void SetContentSize(int w, int h) { m_contentW = w; m_contentH = h; }

    // ---- 실행 ----
    // 부모를 비활성화하고 EndModal() 이 호출될 때까지 돈다. EndModal 에 준 값을 반환.
    int RunModal(HWND parent);
    void EndModal(int result) { m_result = result; m_done = true; }

    // ---- 서브클래스 훅 ----
    // 폰트가 만들어진 직후, 창을 만들기 전에 호출. 텍스트를 재서 SetContentSize() 를 정할 때 쓴다.
    virtual void OnPrepare() {}
    virtual void OnCreateControls() {}
    // 콘텐츠 영역 그리기. 좌표 원점은 클라이언트 왼쪽 위이고, 배경은 이미 칠해져 있다.
    virtual void OnPaintContent(HDC hdc, const RECT& content) { (void)hdc; (void)content; }
    // 메시지를 먼저 받는다. 처리했으면 true 를 반환하고 result 에 반환값을 넣는다.
    // 마우스 좌표(lp)는 클라이언트 기준이다.
    virtual bool OnMessage(UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) {
        (void)msg; (void)wp; (void)lp; (void)result; return false;
    }
    // 모달 루프에서 WM_KEYDOWN 을 먼저 받는다. 처리했으면 true. (기본: Esc = 취소)
    virtual bool OnKey(UINT vk) {
        if (vk == VK_ESCAPE) { OnCloseRequested(); return true; }
        return false;
    }
    virtual void OnCloseRequested() { EndModal(IDCANCEL); }   // X 버튼 / Alt+F4
    virtual void OnDestroyResources() {}                        // 서브클래스가 만든 GDI 자원 해제
    virtual void OnThemeChanged() {}                            // ChangeTheme() 직후 (자식 컨트롤 테마 갱신용)
    virtual bool IsPrimaryButton(int id) const { return id == IDOK || id == IDYES; }

    // ---- 도우미 ----
    HWND AddButton(int id, const wchar_t* text, int x, int y, int w, int h);          // 플랫 오너드로우 버튼
    HWND AddEdit(int id, int x, int y, int w, int h, HFONT font, DWORD extraStyle = 0); // 테마가 적용되는 EDIT
    HWND AddChild(const wchar_t* cls, const wchar_t* text, DWORD style,
                  int x, int y, int w, int h, int id, HFONT font);

    // 실행 중에 테마를 바꾼다 (설정창의 테마 미리보기 등). 브러시·프레임·자식 컨트롤을 다시 칠한다.
    void ChangeTheme(AppTheme theme);

    POINT ContentPoint(LPARAM lp) const;       // lp(마우스 메시지) → 클라이언트 좌표
    const ThemeColors& Colors() const { return GetThemeColors(m_theme); }
    AppTheme Theme() const { return m_theme; }
    HFONT FontNormal() const { return m_font; }
    HFONT FontBold() const { return m_fontBold; }
    HFONT FontMono() const { return m_fontMono; }
    HBRUSH EditBrush() const { return m_editBrush; }
    bool IsDone() const { return m_done; }

    HWND m_hwnd = nullptr;

private:
    static LRESULT CALLBACK StaticProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);
    void PaintAll(HDC hdc);
    void CreateResources();
    void DestroyResources();

    AppTheme m_theme = AppTheme::Light;
    std::wstring m_title;
    int m_contentW = 320, m_contentH = 200;
    int m_result = IDCANCEL;
    bool m_done = false;

    HFONT m_font = nullptr, m_fontBold = nullptr, m_fontMono = nullptr;
    HBRUSH m_bgBrush = nullptr, m_editBrush = nullptr;
};
