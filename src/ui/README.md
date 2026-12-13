# ui/ — 재사용 가능한 UI 계층

이 폴더의 코드는 **1P Note 앱 코드(Settings, MainWindow, DocumentModel 등)를 include 하지 않는다.**
다른 프로젝트에서는 이 폴더만 복사해서 쓸 수 있다. (필요: Windows SDK, C++17)

| 파일 | 역할 |
|---|---|
| `UiTheme.h` | DPI 스케일 `Sc()`, 라이트/다크/시스템 테마 색상표(`GetThemeColors`, 시스템 테마 조회 캐시), 플랫 버튼 그리기 |
| `UiDialog.h/.cpp` | 모달 대화상자 기반 클래스 (윈도우 기본 제목 표시줄 + 플랫 본문, 더블버퍼, 모달 루프, 폰트/브러시 수명) |
| `UiMessageBox.h/.cpp` | 플랫 메시지 박스 (`UiMessageBox()`) — `UiDialog` 사용 예제 겸용 |
| `UiControls.h/.cpp` | 체크박스 그리기 (`UiDrawCheckBox`) |
| `UiShortcutGrid.h/.cpp` | 단축키 편집 격자 (키 캡처, 중복 시 기존 칸 비움 + 빨간 표시, 스크롤바) |
| `UiKeyChord.h/.cpp` | `KeyChord` 값 타입 + 표시 문자열 |
| `UiFlatControls.h` | `FlatComboBox`, `FlatScrollbar` |

## 새 대화상자 만들기
```cpp
class MyDialog : public UiDialog {
public:
    int Show(HWND parent, AppTheme theme) {
        SetTitle(L"제목"); SetTheme(theme); SetContentSize(Sc(400), Sc(200));
        return RunModal(parent);
    }
protected:
    void OnCreateControls() override { AddButton(IDOK, L"확인", Sc(300), Sc(150), Sc(80), Sc(28)); }
    bool OnMessage(UINT m, WPARAM w, LPARAM, LRESULT& r) override {
        if (m == WM_COMMAND && LOWORD(w) == IDOK) { EndModal(IDOK); r = 0; return true; }
        return false;
    }
};
```

## 규칙
- 색은 `Colors()` / `GetThemeColors()` 에서만 가져온다 (직접 RGB 를 쓰지 않는다. 예외: 색 견본 같은 콘텐츠).
- 모든 픽셀 값은 `Sc()` 를 거친다.
- 시스템 테마가 바뀌면 `InvalidateThemeCache()` 를 호출한다 (`WM_SETTINGCHANGE`).
- 앱 전용 개념(설정 구조체, 문서 등)이 필요해지면 이 폴더 안에 넣지 말고 상속/콜백으로 앱 쪽에서 주입한다.
