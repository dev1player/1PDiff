#include "UiI18n.h"
#include <unordered_map>

namespace {
UiLang g_lang = UiLang::Korean;
std::unordered_map<std::wstring, std::wstring>& Table() {
    static std::unordered_map<std::wstring, std::wstring> t;
    return t;
}
// 리터럴 포인터 → 번역 결과 포인터. 리터럴의 주소는 프로그램 수명 동안 유지되고,
// unordered_map 의 값(wstring)도 노드가 이동하지 않으므로 포인터가 안정적이다.
std::unordered_map<const wchar_t*, const wchar_t*>& PtrCache() {
    static std::unordered_map<const wchar_t*, const wchar_t*> c;
    return c;
}

// TrC(문맥 구분) 결과 캐시. 언어가 바뀌면 비운다.
std::unordered_map<std::wstring, const wchar_t*>& CtxCache() {
    static std::unordered_map<std::wstring, const wchar_t*> c;
    return c;
}
void ClearCtxCache() { CtxCache().clear(); }

// UI 계층(ui/)이 직접 쓰는 문자열
const UiTranslation kBuiltin[] = {
    { L"예", L"Yes" },
    { L"아니오", L"No" },
    { L"취소", L"Cancel" },
    { L"확인", L"OK" },
    { L"키 입력...", L"Press keys..." },
};
bool g_builtinRegistered = false;
} // namespace

UiLang UiGetLanguage() { return g_lang; }

void UiSetLanguage(UiLang lang) {
    g_lang = lang;
    PtrCache().clear();
    ClearCtxCache();
    if (!g_builtinRegistered) {
        g_builtinRegistered = true;
        UiRegisterTranslations(kBuiltin, sizeof(kBuiltin) / sizeof(kBuiltin[0]));
    }
}

UiLang UiDetectSystemLanguage() {
    LANGID id = GetUserDefaultUILanguage();
    return (PRIMARYLANGID(id) == LANG_KOREAN) ? UiLang::Korean : UiLang::English;
}

void UiRegisterTranslations(const UiTranslation* table, size_t count) {
    for (size_t i = 0; i < count; ++i) Table()[table[i].ko] = table[i].en;
    PtrCache().clear();
    ClearCtxCache();
}

const wchar_t* Tr(const wchar_t* ko) {
    if (!ko || g_lang == UiLang::Korean) return ko;
    auto& cache = PtrCache();
    auto it = cache.find(ko);
    if (it != cache.end()) return it->second;
    auto m = Table().find(ko);
    const wchar_t* result = (m != Table().end()) ? m->second.c_str() : ko;
    cache[ko] = result;
    return result;
}

const wchar_t* TrC(const wchar_t* ko, const wchar_t* ctx) {
    if (!ko || g_lang == UiLang::Korean) return ko;
    auto& cache = CtxCache();
    std::wstring key = std::wstring(ko) + L"@@" + ctx;
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    auto m = Table().find(key);
    const wchar_t* result = (m != Table().end()) ? m->second.c_str() : ko;
    cache[key] = result;
    return result;
}

std::wstring TrDyn(const std::wstring& ko) {
    if (g_lang == UiLang::Korean) return ko;
    auto m = Table().find(ko);
    return (m != Table().end()) ? m->second : ko;
}
