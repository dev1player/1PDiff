#pragma once
// 다국어(한국어/영어) 지원. 앱 독립.
//  - 소스 코드의 문자열은 "한국어 원문"을 그대로 쓰고, 화면에 표시할 때 Tr() 로 감싼다.
//  - 영어 번역표는 UiRegisterTranslations() 로 등록한다 (번역이 없으면 원문이 그대로 나온다).
//  - 한국어 모드에서는 Tr() 가 원문 포인터를 그대로 돌려주므로 비용이 없다.
#include <windows.h>
#include <string>

enum class UiLang { Korean = 0, English = 1 };

struct UiTranslation {
    const wchar_t* ko;   // 한국어 원문 (키)
    const wchar_t* en;   // 영어
};

UiLang UiGetLanguage();
void   UiSetLanguage(UiLang lang);
// 윈도우 표시 언어가 한국어면 Korean, 그 밖에는 모두 English
UiLang UiDetectSystemLanguage();
void   UiRegisterTranslations(const UiTranslation* table, size_t count);

// 문자열 "리터럴" 전용 (포인터로 캐시한다). 동적으로 만든 문자열을 넘기면 안 된다.
const wchar_t* Tr(const wchar_t* ko);
// 같은 한국어가 문맥에 따라 다른 영어가 되어야 할 때 (예: "추가" = Add / Added).
// 한국어 모드에서는 ko 를 그대로 보여주고, 영어 번역표의 키는 "<ko>@@<ctx>" 형식이다. (리터럴 전용)
const wchar_t* TrC(const wchar_t* ko, const wchar_t* ctx);
// 동적 문자열용 (설정에 저장된 단축키 이름 등)
std::wstring TrDyn(const std::wstring& ko);
