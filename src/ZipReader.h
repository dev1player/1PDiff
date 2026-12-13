#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

struct ZipEntryInfo {
    std::wstring relPath;        // normalized with '/'
    uint16_t compressionMethod = 0; // 0 = Store, 8 = Deflate
    uint32_t compressedSize = 0;
    uint32_t uncompressedSize = 0;
    uint32_t localHeaderOffset = 0;
};

bool IsZipFilePath(const std::wstring& path);
bool ListZipEntries(const std::wstring& zipPath, std::vector<ZipEntryInfo>& outEntries);
bool ReadZipEntryBytes(const std::wstring& zipPath, const ZipEntryInfo& entry, std::vector<uint8_t>& outData);
