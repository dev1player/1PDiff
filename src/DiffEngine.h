#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include "TextLoader.h"

enum class FileDiffStatus {
    Same = 0,
    Modified,
    LeftOnly,
    RightOnly
};

struct DiffFileItem {
    std::wstring relPath;      // Display relative path or file name
    FileSource leftSource;
    FileSource rightSource;
    FileDiffStatus status = FileDiffStatus::Same;
};

enum class DiffRowKind {
    Equal = 0,
    Added,       // Newly added in Right file (Left is blank padding)
    Deleted,     // Deleted from Right file (Left has original line, Right is blank padding)
    Modified,    // Changed line between Left and Right
    EmptyPad     // Alignment padding row
};

struct CharSpan {
    int start = 0;
    int length = 0;
};

struct DiffAlignedRow {
    int leftLineNum = -1;      // 1-based original line index, -1 if padding row
    int rightLineNum = -1;     // 1-based original line index, -1 if padding row
    std::wstring leftText;
    std::wstring rightText;
    DiffRowKind kind = DiffRowKind::Equal;
    std::vector<CharSpan> leftChangedSpans;
    std::vector<CharSpan> rightChangedSpans;
};

struct SideBySideDiffResult {
    std::vector<DiffAlignedRow> rows;
    std::vector<int> hunkStartRows;
    int addedCount = 0;
    int deletedCount = 0;
    int modifiedCount = 0;
};

std::vector<DiffFileItem> ScanCompareTargets(
    const std::wstring& leftTarget,
    const std::wstring& rightTarget,
    bool includeSubfolders,
    bool ignoreCase,
    bool ignoreWhitespace,
    bool compareByFileNameOnly = false);

SideBySideDiffResult ComputeSideBySideDiff(
    const std::vector<std::wstring>& leftLines,
    const std::vector<std::wstring>& rightLines,
    bool rightFileExists,
    bool leftFileExists,
    bool ignoreCase,
    bool ignoreWhitespace);
