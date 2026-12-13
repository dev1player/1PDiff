#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include "ZipReader.h"

enum class SourceKind {
    None = 0,
    FileSystem,
    ZipEntry
};

struct FileSource {
    SourceKind kind = SourceKind::None;
    std::wstring containerPath;   // full path to file on disk, or full path to .zip archive
    std::wstring entryRelPath;    // relative path inside folder or .zip (normalized '/')
    std::wstring displayPath;     // user-visible path
    ZipEntryInfo zipInfo;         // valid when kind == SourceKind::ZipEntry

    bool Exists() const { return kind != SourceKind::None; }
};

enum class TextEncoding {
    Utf8 = 0,
    Utf8Bom,
    Utf16Le,
    Utf16Be,
    Ansi
};

struct LoadedTextFile {
    bool loaded = false;
    bool isBinary = false;
    TextEncoding encoding = TextEncoding::Utf8;
    std::vector<std::wstring> lines;
};

bool HasKnownBinaryExtension(const std::wstring& path);
LoadedTextFile LoadTextFromSource(const FileSource& src);
bool SaveTextToFile(const std::wstring& filePath, const std::vector<std::wstring>& lines, TextEncoding encoding);
