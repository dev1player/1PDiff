#pragma once
// 앱 디자인에 맞춘 플랫 메시지 박스.
// type: MB_OK / MB_YESNO / MB_YESNOCANCEL (+ MB_DEFBUTTON1~3). 반환: IDOK / IDYES / IDNO / IDCANCEL
//  - Enter = 기본 버튼, Esc/X = 취소 계열 버튼, Y/N 키 = 예/아니오
//  - 기본 버튼이 강조색으로 표시된다 (MB_DEFBUTTON2 를 주면 "아니오" 가 기본 + 강조)
#include <windows.h>
#include "UiTheme.h"

int UiMessageBox(HWND parent, const wchar_t* text, const wchar_t* caption, UINT type, AppTheme theme);
