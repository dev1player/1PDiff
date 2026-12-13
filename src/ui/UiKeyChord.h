#pragma once
// 단축키 조합 값 형식 (앱 독립). 설정 파일 저장/해석은 사용하는 쪽에서 한다.
#include <windows.h>
#include <string>

struct KeyChord {
    UINT modifiers = 0; // MOD_CONTROL, MOD_ALT, MOD_SHIFT
    UINT vk = 0;        // Virtual key code (0 = empty)

    bool IsEmpty() const { return vk == 0; }
    bool operator==(const KeyChord& o) const { return modifiers == o.modifiers && vk == o.vk; }
    bool operator!=(const KeyChord& o) const { return !(*this == o); }
};

// "Ctrl+Shift+S" 같은 표시용 문자열
std::wstring KeyChordToString(const KeyChord& chord);
