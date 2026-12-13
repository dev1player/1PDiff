#pragma once
// 소형 오너드로우 컨트롤 그리기 도우미 (앱 독립)
#include <windows.h>
#include "UiTheme.h"
#include <algorithm>

// BS_OWNERDRAW 버튼을 "체크박스"로 그린다. 글자는 창 텍스트를 사용한다.
// bg: 체크박스가 놓인 영역의 배경색 (패널 색과 맞추기 위해 호출하는 쪽이 지정)
void UiDrawCheckBox(const DRAWITEMSTRUCT* dis, AppTheme theme, bool checked, COLORREF bg);
