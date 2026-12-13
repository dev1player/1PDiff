#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include "Theme.h"
#include "ui/UiI18n.h"
#include "ui/UiKeyChord.h"

enum class ActionId {
    NewWorkspace = 0,
    SaveFile,
    SaveAll,
    Find,
    ToggleList,
    ToggleMinimap,
    RefreshList,
    PrevDiff,
    NextDiff,
    CopyBlockToRight,
    CopyBlockToLeft,
    OpenSettings,
    CloseTab,
    CloseAll,
    Count
};

struct ShortcutEntry {
    ActionId id;
    std::wstring name;
    KeyChord key1;
    KeyChord key2;
};

struct AppSettings {
    // 일반
    std::wstring defaultFontName = L"D2Coding";
    int defaultFontSize = 10;
    bool showLineNumbers = true;
    bool syncScroll = true;
    bool showMinimap = true;
    UiLang language = UiLang::Korean;   // 최초 실행(설정 파일 없음)이면 윈도우 표시 언어로 결정 (한국어면 한국어, 그 외 영어)

    // 외형
    AppTheme theme = AppTheme::System;
    bool useCustomDiffColors = false;
    COLORREF colorAdded = RGB(219, 234, 254);     // 파란색 (추가)
    COLORREF colorDeleted = RGB(254, 226, 226);   // 빨간색 (삭제)
    COLORREF colorModified = RGB(220, 252, 231);  // 초록색 (변경)

    // 사이드패널 (리스트)
    bool onlyShowDiffFiles = false;
    bool showDeletedFiles = true;
    bool showAddedFiles = true;
    bool compareByFileNameOnly = false;
    bool includeSubfolders = true;
    bool ignoreCase = false;
    bool ignoreWhitespace = false;
    int listDockSide = 0;   // 0 = Left, 1 = Right
    int listDockWidth = 310;

    // 창 배치
    bool hasWindowPlacement = false;
    int winX = 0;
    int winY = 0;
    int winW = 1360;
    int winH = 860;
    bool winMaximized = false;
    std::wstring winMonitorName;

    // 최근 비교 경로
    std::wstring lastLeftPath;
    std::wstring lastRightPath;

    std::vector<ShortcutEntry> shortcuts;

    AppSettings();
    void ResetShortcutsToDefault();
    void ResetDiffColorsToDefault();
    COLORREF EffectiveAddedColor() const;
    COLORREF EffectiveDeletedColor() const;
    COLORREF EffectiveModifiedColor() const;
    bool MatchAction(UINT modifiers, UINT vk, ActionId& outAction) const;

    void Load(const std::wstring& filePath);
    void Save(const std::wstring& filePath) const;
};

std::wstring GetSettingsFilePath();
std::wstring GetDefaultCodeFontName();
