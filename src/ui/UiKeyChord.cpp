#include "UiKeyChord.h"

std::wstring KeyChordToString(const KeyChord& chord) {
    if (chord.IsEmpty()) return L"";
    std::wstring res;
    if (chord.modifiers & MOD_CONTROL) res += L"Ctrl+";
    if (chord.modifiers & MOD_ALT)     res += L"Alt+";
    if (chord.modifiers & MOD_SHIFT)   res += L"Shift+";

    UINT vk = chord.vk;
    if (vk >= 'A' && vk <= 'Z') {
        res += (wchar_t)vk;
    } else if (vk >= '0' && vk <= '9') {
        res += (wchar_t)vk;
    } else if (vk >= VK_F1 && vk <= VK_F12) {
        res += L"F" + std::to_wstring(vk - VK_F1 + 1);
    } else {
        switch (vk) {
        case VK_OEM_COMMA:  res += L","; break;
        case VK_OEM_PERIOD: res += L"."; break;
        case VK_SPACE:      res += L"Space"; break;
        case VK_TAB:        res += L"Tab"; break;
        case VK_RETURN:     res += L"Enter"; break;
        case VK_ESCAPE:     res += L"Esc"; break;
        case VK_DELETE:     res += L"Del"; break;
        case VK_INSERT:     res += L"Ins"; break;
        case VK_HOME:       res += L"Home"; break;
        case VK_END:        res += L"End"; break;
        case VK_PRIOR:      res += L"PgUp"; break;
        case VK_NEXT:       res += L"PgDn"; break;
        case VK_UP:         res += L"Up"; break;
        case VK_DOWN:       res += L"Down"; break;
        case VK_LEFT:       res += L"Left"; break;
        case VK_RIGHT:      res += L"Right"; break;
        default: {
            UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
            wchar_t buf[64] = {};
            if (GetKeyNameTextW((LONG)(scan << 16), buf, 64) > 0) {
                res += buf;
            } else {
                res += L"VK_" + std::to_wstring(vk);
            }
            break;
        }
        }
    }
    return res;
}
