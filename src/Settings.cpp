#include "Settings.h"
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdio>

namespace {

std::string WStringToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out(sz, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &out[0], sz, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWString(const std::string& s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring out(sz, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], sz);
    return out;
}

int CALLBACK EnumFontCheckProc(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp) {
    *reinterpret_cast<bool*>(lp) = true;
    return 0;
}

bool IsFontInstalled(const wchar_t* face) {
    HDC dc = GetDC(nullptr);
    if (!dc) return false;
    LOGFONTW lf = {};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy_s(lf.lfFaceName, face, LF_FACESIZE - 1);
    bool found = false;
    EnumFontFamiliesExW(dc, &lf, EnumFontCheckProc, reinterpret_cast<LPARAM>(&found), 0);
    ReleaseDC(nullptr, dc);
    return found;
}

const char* ActionIdToKey(ActionId id) {
    switch (id) {
    case ActionId::NewWorkspace:     return "NewWorkspace";
    case ActionId::SaveFile:         return "SaveFile";
    case ActionId::SaveAll:          return "SaveAll";
    case ActionId::Find:             return "Find";
    case ActionId::ToggleList:       return "ToggleList";
    case ActionId::ToggleMinimap:    return "ToggleMinimap";
    case ActionId::RefreshList:      return "RefreshList";
    case ActionId::PrevDiff:         return "PrevDiff";
    case ActionId::NextDiff:         return "NextDiff";
    case ActionId::CopyBlockToRight: return "CopyBlockToRight";
    case ActionId::CopyBlockToLeft:  return "CopyBlockToLeft";
    case ActionId::OpenSettings:     return "OpenSettings";
    case ActionId::CloseTab:         return "CloseTab";
    case ActionId::CloseAll:         return "CloseAll";
    default:                         return "";
    }
}

bool KeyToActionId(const std::string& key, ActionId& outId) {
    if (key == "NewWorkspace")     { outId = ActionId::NewWorkspace; return true; }
    if (key == "SaveFile")         { outId = ActionId::SaveFile; return true; }
    if (key == "SaveAll")          { outId = ActionId::SaveAll; return true; }
    if (key == "Find")             { outId = ActionId::Find; return true; }
    if (key == "ToggleList")       { outId = ActionId::ToggleList; return true; }
    if (key == "ToggleMinimap")    { outId = ActionId::ToggleMinimap; return true; }
    if (key == "RefreshList")      { outId = ActionId::RefreshList; return true; }
    if (key == "PrevDiff")         { outId = ActionId::PrevDiff; return true; }
    if (key == "NextDiff")         { outId = ActionId::NextDiff; return true; }
    if (key == "CopyBlockToRight") { outId = ActionId::CopyBlockToRight; return true; }
    if (key == "CopyBlockToLeft")  { outId = ActionId::CopyBlockToLeft; return true; }
    if (key == "OpenSettings")     { outId = ActionId::OpenSettings; return true; }
    if (key == "CloseTab")         { outId = ActionId::CloseTab; return true; }
    if (key == "CloseAll")         { outId = ActionId::CloseAll; return true; }
    return false;
}

bool LegacyV1IdToActionId(int v1Id, ActionId& outId) {
    switch (v1Id) {
    case 0:  outId = ActionId::NewWorkspace; return true;
    case 1:  outId = ActionId::SaveFile; return true;
    case 2:  outId = ActionId::SaveAll; return true;
    case 3:  outId = ActionId::Find; return true;
    case 4:  outId = ActionId::ToggleList; return true;
    case 5:  outId = ActionId::RefreshList; return true;
    case 6:  outId = ActionId::PrevDiff; return true;
    case 7:  outId = ActionId::NextDiff; return true;
    case 8:  outId = ActionId::OpenSettings; return true;
    case 9:  outId = ActionId::CloseTab; return true;
    case 10: outId = ActionId::CloseAll; return true;
    default: return false;
    }
}

} // namespace

std::wstring GetDefaultCodeFontName() {
    if (IsFontInstalled(L"D2Coding")) return L"D2Coding";
    if (IsFontInstalled(L"Consolas")) return L"Consolas";
    return L"맑은 고딕";
}

AppSettings::AppSettings() {
    language = UiDetectSystemLanguage();   // 설정 파일이 없을 때의 기본값
    defaultFontName = GetDefaultCodeFontName();
    ResetDiffColorsToDefault();
    ResetShortcutsToDefault();
}

void AppSettings::ResetDiffColorsToDefault() {
    useCustomDiffColors = false;
    colorAdded = RGB(219, 234, 254);     // 파란색
    colorDeleted = RGB(254, 226, 226);   // 빨간색
    colorModified = RGB(220, 252, 231);  // 초록색
}

COLORREF AppSettings::EffectiveAddedColor() const {
    if (useCustomDiffColors) return colorAdded;
    return (ResolveTheme(theme) == AppTheme::Dark) ? RGB(28, 56, 94) : RGB(219, 234, 254);
}

COLORREF AppSettings::EffectiveDeletedColor() const {
    if (useCustomDiffColors) return colorDeleted;
    return (ResolveTheme(theme) == AppTheme::Dark) ? RGB(92, 34, 38) : RGB(254, 226, 226);
}

COLORREF AppSettings::EffectiveModifiedColor() const {
    if (useCustomDiffColors) return colorModified;
    return (ResolveTheme(theme) == AppTheme::Dark) ? RGB(28, 72, 46) : RGB(220, 252, 231);
}

void AppSettings::ResetShortcutsToDefault() {
    shortcuts = {
        { ActionId::NewWorkspace,     L"새 작업",                { MOD_CONTROL, 'N' }, {} },
        { ActionId::SaveFile,         L"저장",                   { MOD_CONTROL, 'S' }, {} },
        { ActionId::SaveAll,          L"모두 저장",              { MOD_CONTROL | MOD_SHIFT, 'S' }, {} },
        { ActionId::Find,             L"찾기",                   { MOD_CONTROL, 'F' }, {} },
        { ActionId::ToggleList,       L"리스트 패널 보기",       { MOD_ALT, '1' }, { 0, VK_F2 } },
        { ActionId::ToggleMinimap,    L"미니맵 보기",            { 0, VK_F3 }, {} },
        { ActionId::RefreshList,      L"새로 고침",              { 0, VK_F5 }, { MOD_CONTROL, 'R' } },
        { ActionId::PrevDiff,         L"이전 차이 이동",         { MOD_ALT, VK_UP }, { 0, VK_F7 } },
        { ActionId::NextDiff,         L"다음 차이 이동",         { MOD_ALT, VK_DOWN }, { 0, VK_F8 } },
        { ActionId::CopyBlockToRight, L"차이 블록 오른쪽 복사",  { MOD_ALT, VK_RIGHT }, {} },
        { ActionId::CopyBlockToLeft,  L"차이 블록 왼쪽 복사",    { MOD_ALT, VK_LEFT }, {} },
        { ActionId::OpenSettings,     L"설정 열기",              { MOD_CONTROL, VK_OEM_COMMA }, {} },
        { ActionId::CloseTab,         L"현재 탭 닫기",           { MOD_CONTROL, 'W' }, {} },
        { ActionId::CloseAll,         L"모든 탭 닫기",           { MOD_CONTROL | MOD_SHIFT, 'W' }, {} }
    };
}

bool AppSettings::MatchAction(UINT modifiers, UINT vk, ActionId& outAction) const {
    if (vk == 0) return false;
    KeyChord target{ modifiers, vk };
    for (const auto& sc : shortcuts) {
        if ((!sc.key1.IsEmpty() && sc.key1 == target) ||
            (!sc.key2.IsEmpty() && sc.key2 == target)) {
            outAction = sc.id;
            return true;
        }
    }
    return false;
}

std::wstring GetSettingsFilePath() {
    wchar_t buf[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, buf)) && buf[0]) {
        std::wstring dir = std::wstring(buf) + L"\\1P";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\1PDiff_settings.cfg";
    }
    return L"1PDiff_settings.cfg";
}

void AppSettings::Save(const std::wstring& filePath) const {
    std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
    if (!ofs) return;
    ofs << "CFG_VER=2\n";
    ofs << "FONT=" << WStringToUtf8(defaultFontName) << "\n";
    ofs << "SIZE=" << defaultFontSize << "\n";
    ofs << "LINENUM=" << (showLineNumbers ? 1 : 0) << "\n";
    ofs << "SYNCSCROLL=" << (syncScroll ? 1 : 0) << "\n";
    ofs << "MINIMAP=" << (showMinimap ? 1 : 0) << "\n";
    ofs << "LANG=" << (int)language << "\n";   // 0 = 한국어, 1 = English
    ofs << "THEME=" << (int)theme << "\n";
    ofs << "CUSTOM_DIFF_COL=" << (useCustomDiffColors ? 1 : 0) << "\n";
    ofs << "COL_ADDED=" << (unsigned int)colorAdded << "\n";
    ofs << "COL_DELETED=" << (unsigned int)colorDeleted << "\n";
    ofs << "COL_MODIFIED=" << (unsigned int)colorModified << "\n";
    ofs << "ONLY_DIFF=" << (onlyShowDiffFiles ? 1 : 0) << "\n";
    ofs << "SHOW_DELETED=" << (showDeletedFiles ? 1 : 0) << "\n";
    ofs << "SHOW_ADDED=" << (showAddedFiles ? 1 : 0) << "\n";
    ofs << "COMPARE_FILENAME_ONLY=" << (compareByFileNameOnly ? 1 : 0) << "\n";
    ofs << "SUBFOLDERS=" << (includeSubfolders ? 1 : 0) << "\n";
    ofs << "IGNORE_CASE=" << (ignoreCase ? 1 : 0) << "\n";
    ofs << "IGNORE_WS=" << (ignoreWhitespace ? 1 : 0) << "\n";
    ofs << "LIST_SIDE=" << listDockSide << "\n";
    ofs << "LIST_W=" << listDockWidth << "\n";
    ofs << "WIN_HAS=" << (hasWindowPlacement ? 1 : 0) << "\n";
    ofs << "WIN_X=" << winX << "\n";
    ofs << "WIN_Y=" << winY << "\n";
    ofs << "WIN_W=" << winW << "\n";
    ofs << "WIN_H=" << winH << "\n";
    ofs << "WIN_MAX=" << (winMaximized ? 1 : 0) << "\n";
    ofs << "WIN_MON=" << WStringToUtf8(winMonitorName) << "\n";
    ofs << "LAST_LEFT=" << WStringToUtf8(lastLeftPath) << "\n";
    ofs << "LAST_RIGHT=" << WStringToUtf8(lastRightPath) << "\n";
    for (const auto& sc : shortcuts) {
        const char* actKey = ActionIdToKey(sc.id);
        if (actKey[0] == '\0') continue;
        ofs << "SC_KEY=" << actKey << ","
            << sc.key1.modifiers << "," << sc.key1.vk << ","
            << sc.key2.modifiers << "," << sc.key2.vk << "\n";
    }
}

void AppSettings::Load(const std::wstring& filePath) {
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs) return;
    int cfgVer = 1;
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        try {
            if (key == "CFG_VER") cfgVer = std::stoi(val);
            else if (key == "FONT") defaultFontName = Utf8ToWString(val);
            else if (key == "SIZE") defaultFontSize = (std::max)(8, (std::min)(36, std::stoi(val)));
            else if (key == "LINENUM") showLineNumbers = (val == "1");
            else if (key == "SYNCSCROLL") syncScroll = (val == "1");
            else if (key == "MINIMAP") showMinimap = (val == "1");
            else if (key == "LANG") language = (val == "1") ? UiLang::English : UiLang::Korean;
            else if (key == "THEME") {
                if (val == "1") theme = AppTheme::Light;
                else if (val == "2") theme = AppTheme::Dark;
                else theme = AppTheme::System;
            }
            else if (key == "CUSTOM_DIFF_COL") useCustomDiffColors = (val == "1");
            else if (key == "COL_ADDED") colorAdded = (COLORREF)std::stoul(val);
            else if (key == "COL_DELETED") colorDeleted = (COLORREF)std::stoul(val);
            else if (key == "COL_MODIFIED") colorModified = (COLORREF)std::stoul(val);
            else if (key == "ONLY_DIFF") onlyShowDiffFiles = (val == "1");
            else if (key == "SHOW_DELETED") showDeletedFiles = (val == "1");
            else if (key == "SHOW_ADDED") showAddedFiles = (val == "1");
            else if (key == "COMPARE_FILENAME_ONLY") compareByFileNameOnly = (val == "1");
            else if (key == "SUBFOLDERS") includeSubfolders = (val == "1");
            else if (key == "IGNORE_CASE") ignoreCase = (val == "1");
            else if (key == "IGNORE_WS") ignoreWhitespace = (val == "1");
            else if (key == "LIST_SIDE") listDockSide = std::stoi(val);
            else if (key == "LIST_W") listDockWidth = (std::max)(220, (std::min)(620, std::stoi(val)));
            else if (key == "WIN_HAS") hasWindowPlacement = (val == "1");
            else if (key == "WIN_X") winX = std::stoi(val);
            else if (key == "WIN_Y") winY = std::stoi(val);
            else if (key == "WIN_W") winW = std::stoi(val);
            else if (key == "WIN_H") winH = std::stoi(val);
            else if (key == "WIN_MAX") winMaximized = (val == "1");
            else if (key == "WIN_MON") winMonitorName = Utf8ToWString(val);
            else if (key == "LAST_LEFT") lastLeftPath = Utf8ToWString(val);
            else if (key == "LAST_RIGHT") lastRightPath = Utf8ToWString(val);
            else if (key == "SC_KEY") {
                std::stringstream ss(val);
                std::string tok;
                std::vector<std::string> parts;
                while (std::getline(ss, tok, ',')) parts.push_back(tok);
                ActionId id;
                if (parts.size() == 5 && KeyToActionId(parts[0], id)) {
                    for (auto& sc : shortcuts) {
                        if (sc.id == id) {
                            sc.key1 = { (UINT)std::stoul(parts[1]), (UINT)std::stoul(parts[2]) };
                            sc.key2 = { (UINT)std::stoul(parts[3]), (UINT)std::stoul(parts[4]) };
                            break;
                        }
                    }
                }
            }
            else if (key == "SC") {
                std::stringstream ss(val);
                std::string tok;
                std::vector<int> nums;
                while (std::getline(ss, tok, ',')) nums.push_back(std::stoi(tok));
                if (nums.size() == 5) {
                    ActionId id;
                    bool ok = (cfgVer < 2)
                        ? LegacyV1IdToActionId(nums[0], id)
                        : (nums[0] >= 0 && nums[0] < (int)ActionId::Count ? (id = (ActionId)nums[0], true) : false);
                    if (ok) {
                        for (auto& sc : shortcuts) {
                            if (sc.id == id) {
                                sc.key1 = { (UINT)nums[1], (UINT)nums[2] };
                                sc.key2 = { (UINT)nums[3], (UINT)nums[4] };
                                break;
                            }
                        }
                    }
                }
            }
        } catch (...) {}
    }
}
