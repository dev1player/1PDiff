#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <ole2.h>
#include <commctrl.h>
#include "MainWindow.h"
#include "Theme.h"
#include "ui/UiI18n.h"
#include "Strings_en.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "shell32.lib")

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    InitUiDpi();

    // 번역표 등록 + 임시로 윈도우 언어 적용 (설정 파일을 읽은 뒤 MainWindow::Create 에서 최종 언어로 다시 설정)
    RegisterAppTranslations();
    UiSetLanguage(UiDetectSystemLanguage());

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    OleInitialize(nullptr);

    MainWindow mainWnd;
    if (!mainWnd.Create(hInst, nCmdShow)) {
        OleUninitialize();
        return -1;
    }

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (mainWnd.HandleShortcutMessage(msg)) {
            continue;
        }
        HWND hFind = mainWnd.GetFindDialogHwnd();
        if (hFind && IsWindowVisible(hFind) && IsDialogMessageW(hFind, &msg)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    OleUninitialize();
    return (int)msg.wParam;
}
