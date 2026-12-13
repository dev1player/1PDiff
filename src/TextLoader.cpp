#include "TextLoader.h"
#include <fstream>
#include <algorithm>

namespace {

bool IsStrictUtf8(const uint8_t* data, size_t len) {
    size_t i = 0;
    while (i < len) {
        uint8_t c = data[i];
        if (c <= 0x7F) {
            ++i;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 >= len || (data[i + 1] & 0xC0) != 0x80 || c < 0xC2) return false;
            i += 2;
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 >= len || (data[i + 1] & 0xC0) != 0x80 || (data[i + 2] & 0xC0) != 0x80) return false;
            if (c == 0xE0 && data[i + 1] < 0xA0) return false;
            i += 3;
        } else if ((c & 0xF8) == 0xF0) {
            if (i + 3 >= len || (data[i + 1] & 0xC0) != 0x80 || (data[i + 2] & 0xC0) != 0x80 || (data[i + 3] & 0xC0) != 0x80) return false;
            if (c == 0xF0 && data[i + 1] < 0x90) return false;
            if (c > 0xF4) return false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

void SplitLines(const std::wstring& text, std::vector<std::wstring>& outLines) {
    outLines.clear();
    size_t start = 0;
    const size_t n = text.size();
    for (size_t i = 0; i < n; ++i) {
        if (text[i] == L'\r') {
            outLines.push_back(text.substr(start, i - start));
            if (i + 1 < n && text[i + 1] == L'\n') ++i;
            start = i + 1;
        } else if (text[i] == L'\n') {
            outLines.push_back(text.substr(start, i - start));
            start = i + 1;
        }
    }
    outLines.push_back(text.substr(start));
}

} // namespace

bool HasKnownBinaryExtension(const std::wstring& path) {
    size_t dot = path.find_last_of(L'.');
    size_t slash = path.find_last_of(L"\\/");
    if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash)) return false;
    std::wstring ext = path.substr(dot);
    for (wchar_t& ch : ext) ch = (wchar_t)towlower(ch);
    static const wchar_t* kBinExts[] = {
        L".exe", L".dll", L".obj", L".pdb", L".lib", L".exp", L".ilk", L".pch", L".idb",
        L".png", L".jpg", L".jpeg", L".gif", L".bmp", L".ico", L".webp", L".tiff",
        L".zip", L".7z", L".rar", L".tar", L".gz", L".xz", L".cab", L".jar", L".war",
        L".pdf", L".doc", L".docx", L".xls", L".xlsx", L".ppt", L".pptx",
        L".mp3", L".mp4", L".wav", L".avi", L".mkv", L".flac", L".ogg",
        L".bin", L".dat", L".db", L".sqlite", L".so", L".a", L".dylib", L".class", L".pyc"
    };
    for (const wchar_t* b : kBinExts) {
        if (ext == b) return true;
    }
    return false;
}

LoadedTextFile LoadTextFromSource(const FileSource& src) {
    LoadedTextFile res;
    if (!src.Exists()) return res;

    std::vector<uint8_t> bytes;
    if (src.kind == SourceKind::FileSystem) {
        std::ifstream ifs(src.containerPath, std::ios::binary | std::ios::ate);
        if (!ifs) return res;
        std::streamoff sz = ifs.tellg();
        if (sz < 0) return res;
        bytes.resize((size_t)sz);
        ifs.seekg(0, std::ios::beg);
        if (sz > 0) {
            ifs.read(reinterpret_cast<char*>(bytes.data()), sz);
            if (!ifs) return res;
        }
    } else if (src.kind == SourceKind::ZipEntry) {
        if (!ReadZipEntryBytes(src.containerPath, src.zipInfo, bytes)) return res;
    }

    res.loaded = true;
    if (bytes.empty()) {
        res.encoding = TextEncoding::Utf8;
        res.lines.push_back(L"");
        return res;
    }

    std::wstring wideText;
    if (bytes.size() >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) {
        res.encoding = TextEncoding::Utf16Le;
        size_t wlen = (bytes.size() - 2) / 2;
        wideText.resize(wlen);
        for (size_t i = 0; i < wlen; ++i) {
            wideText[i] = (wchar_t)((uint16_t)bytes[2 + i * 2] | ((uint16_t)bytes[2 + i * 2 + 1] << 8));
        }
    } else if (bytes.size() >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF) {
        res.encoding = TextEncoding::Utf16Be;
        size_t wlen = (bytes.size() - 2) / 2;
        wideText.resize(wlen);
        for (size_t i = 0; i < wlen; ++i) {
            wideText[i] = (wchar_t)(((uint16_t)bytes[2 + i * 2] << 8) | (uint16_t)bytes[2 + i * 2 + 1]);
        }
    } else {
        // Check for NUL bytes (binary indicator)
        size_t probe = (std::min<size_t>)(bytes.size(), 8192);
        for (size_t i = 0; i < probe; ++i) {
            if (bytes[i] == 0) {
                res.isBinary = true;
                return res;
            }
        }
        size_t offset = 0;
        UINT cp = CP_UTF8;
        if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
            res.encoding = TextEncoding::Utf8Bom;
            offset = 3;
            cp = CP_UTF8;
        } else if (IsStrictUtf8(bytes.data(), bytes.size())) {
            res.encoding = TextEncoding::Utf8;
            cp = CP_UTF8;
        } else {
            res.encoding = TextEncoding::Ansi;
            cp = CP_ACP;
        }
        int srcLen = (int)(bytes.size() - offset);
        if (srcLen > 0) {
            int wlen = MultiByteToWideChar(cp, 0, reinterpret_cast<const char*>(bytes.data() + offset), srcLen, nullptr, 0);
            if (wlen > 0) {
                wideText.resize(wlen);
                MultiByteToWideChar(cp, 0, reinterpret_cast<const char*>(bytes.data() + offset), srcLen, &wideText[0], wlen);
            }
        }
    }

    SplitLines(wideText, res.lines);
    return res;
}

bool SaveTextToFile(const std::wstring& filePath, const std::vector<std::wstring>& lines, TextEncoding encoding) {
    std::wstring joined;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) joined += L"\r\n";
        joined += lines[i];
    }

    std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;

    if (encoding == TextEncoding::Utf16Le) {
        uint8_t bom[2] = { 0xFF, 0xFE };
        ofs.write(reinterpret_cast<const char*>(bom), 2);
        for (wchar_t ch : joined) {
            uint8_t b[2] = { (uint8_t)(ch & 0xFF), (uint8_t)((ch >> 8) & 0xFF) };
            ofs.write(reinterpret_cast<const char*>(b), 2);
        }
        return (bool)ofs;
    }
    if (encoding == TextEncoding::Utf16Be) {
        uint8_t bom[2] = { 0xFE, 0xFF };
        ofs.write(reinterpret_cast<const char*>(bom), 2);
        for (wchar_t ch : joined) {
            uint8_t b[2] = { (uint8_t)((ch >> 8) & 0xFF), (uint8_t)(ch & 0xFF) };
            ofs.write(reinterpret_cast<const char*>(b), 2);
        }
        return (bool)ofs;
    }

    if (encoding == TextEncoding::Utf8Bom) {
        uint8_t bom[3] = { 0xEF, 0xBB, 0xBF };
        ofs.write(reinterpret_cast<const char*>(bom), 3);
    }
    UINT cp = (encoding == TextEncoding::Ansi) ? CP_ACP : CP_UTF8;
    if (!joined.empty()) {
        int mlen = WideCharToMultiByte(cp, 0, joined.c_str(), (int)joined.size(), nullptr, 0, nullptr, nullptr);
        if (mlen > 0) {
            std::string buf(mlen, 0);
            WideCharToMultiByte(cp, 0, joined.c_str(), (int)joined.size(), &buf[0], mlen, nullptr, nullptr);
            ofs.write(buf.data(), buf.size());
        }
    }
    return (bool)ofs;
}
