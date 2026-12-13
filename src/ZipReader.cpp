#include "ZipReader.h"
#include <fstream>
#include <algorithm>
#include <cstring>

namespace {

inline uint16_t ReadU16LE(const uint8_t* p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

inline uint32_t ReadU32LE(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

std::wstring DecodeZipFileName(const char* raw, size_t len, bool utf8Flag) {
    if (len == 0) return {};
    UINT cp = utf8Flag ? CP_UTF8 : CP_ACP;
    int sz = MultiByteToWideChar(cp, 0, raw, (int)len, nullptr, 0);
    if (sz <= 0 && utf8Flag) {
        cp = CP_ACP;
        sz = MultiByteToWideChar(cp, 0, raw, (int)len, nullptr, 0);
    }
    if (sz <= 0) return {};
    std::wstring out(sz, 0);
    MultiByteToWideChar(cp, 0, raw, (int)len, &out[0], sz);
    for (wchar_t& ch : out) {
        if (ch == L'\\') ch = L'/';
    }
    while (!out.empty() && out.front() == L'/') out.erase(out.begin());
    return out;
}

// Minimal RFC 1951 DEFLATE decompressor (supports uncompressed, fixed Huffman, and dynamic Huffman blocks)
class BitReader {
public:
    BitReader(const uint8_t* data, size_t size) : m_data(data), m_size(size) {}

    bool EnsureBits(int n) {
        while (m_bitCount < n) {
            if (m_bytePos >= m_size) return false;
            m_bitBuf |= (uint32_t)m_data[m_bytePos++] << m_bitCount;
            m_bitCount += 8;
        }
        return true;
    }

    uint32_t ReadBits(int n) {
        if (!EnsureBits(n)) return 0;
        uint32_t val = m_bitBuf & ((1u << n) - 1u);
        m_bitBuf >>= n;
        m_bitCount -= n;
        return val;
    }

    void AlignToByte() {
        int skip = m_bitCount & 7;
        m_bitBuf >>= skip;
        m_bitCount -= skip;
    }

    bool ReadBytesRaw(uint8_t* dst, size_t count) {
        AlignToByte();
        while (count > 0 && m_bitCount >= 8) {
            *dst++ = (uint8_t)(m_bitBuf & 0xFF);
            m_bitBuf >>= 8;
            m_bitCount -= 8;
            --count;
        }
        if (m_bytePos + count > m_size) return false;
        if (count > 0) {
            std::memcpy(dst, m_data + m_bytePos, count);
            m_bytePos += count;
        }
        return true;
    }

    bool Eof() const { return m_bytePos >= m_size && m_bitCount == 0; }

private:
    const uint8_t* m_data = nullptr;
    size_t m_size = 0;
    size_t m_bytePos = 0;
    uint32_t m_bitBuf = 0;
    int m_bitCount = 0;
};

struct HuffmanTable {
    static constexpr int MAX_BITS = 15;
    int count[MAX_BITS + 1] = {};
    int symbol[320] = {};
    int maxCodeLen = 0;

    bool Build(const uint8_t* lengths, int numSymbols) {
        std::memset(count, 0, sizeof(count));
        maxCodeLen = 0;
        for (int i = 0; i < numSymbols; ++i) {
            if (lengths[i] > MAX_BITS) return false;
            count[lengths[i]]++;
            if (lengths[i] > maxCodeLen) maxCodeLen = lengths[i];
        }
        if (maxCodeLen == 0) return true;
        int offsets[MAX_BITS + 1] = {};
        int sum = 0;
        for (int bits = 1; bits <= MAX_BITS; ++bits) {
            offsets[bits] = sum;
            sum += count[bits];
        }
        for (int i = 0; i < numSymbols; ++i) {
            uint8_t len = lengths[i];
            if (len > 0) {
                symbol[offsets[len]++] = i;
            }
        }
        return true;
    }

    int Decode(BitReader& br) const {
        int code = 0;
        int first = 0;
        int index = 0;
        for (int len = 1; len <= maxCodeLen; ++len) {
            if (!br.EnsureBits(1)) return -1;
            code |= (int)br.ReadBits(1);
            int c = count[len];
            if (code - c < first) {
                return symbol[index + (code - first)];
            }
            index += c;
            first += c;
            first <<= 1;
            code <<= 1;
        }
        return -1;
    }
};

bool InflateRaw(const uint8_t* src, size_t srcLen, std::vector<uint8_t>& out, size_t expectedSize) {
    out.clear();
    if (expectedSize > 0) out.reserve(expectedSize);
    BitReader br(src, srcLen);

    static const int kLenBase[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const int kLenExtra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const int kDistBase[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    static const int kDistExtra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };
    static const int kCodeOrder[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };

    bool bfinal = false;
    while (!bfinal) {
        if (!br.EnsureBits(3)) return false;
        bfinal = (br.ReadBits(1) != 0);
        uint32_t btype = br.ReadBits(2);

        if (btype == 0) {
            // Stored block
            uint8_t hdr[4] = {};
            if (!br.ReadBytesRaw(hdr, 4)) return false;
            uint16_t len = ReadU16LE(hdr);
            uint16_t nlen = ReadU16LE(hdr + 2);
            if ((uint16_t)~len != nlen) return false;
            size_t oldSz = out.size();
            out.resize(oldSz + len);
            if (len > 0 && !br.ReadBytesRaw(out.data() + oldSz, len)) return false;
        } else if (btype == 1 || btype == 2) {
            HuffmanTable litLenTable, distTable;
            if (btype == 1) {
                uint8_t litLens[288];
                for (int i = 0; i <= 143; ++i) litLens[i] = 8;
                for (int i = 144; i <= 255; ++i) litLens[i] = 9;
                for (int i = 256; i <= 279; ++i) litLens[i] = 7;
                for (int i = 280; i <= 287; ++i) litLens[i] = 8;
                uint8_t distLens[32];
                for (int i = 0; i < 32; ++i) distLens[i] = 5;
                if (!litLenTable.Build(litLens, 288) || !distTable.Build(distLens, 32)) return false;
            } else {
                if (!br.EnsureBits(14)) return false;
                int hlit = (int)br.ReadBits(5) + 257;
                int hdist = (int)br.ReadBits(5) + 1;
                int hclen = (int)br.ReadBits(4) + 4;
                uint8_t clLens[19] = {};
                for (int i = 0; i < hclen; ++i) {
                    if (!br.EnsureBits(3)) return false;
                    clLens[kCodeOrder[i]] = (uint8_t)br.ReadBits(3);
                }
                HuffmanTable clTable;
                if (!clTable.Build(clLens, 19)) return false;

                int totalCodes = hlit + hdist;
                std::vector<uint8_t> codeLens(totalCodes, 0);
                int idx = 0;
                while (idx < totalCodes) {
                    int sym = clTable.Decode(br);
                    if (sym < 0) return false;
                    if (sym <= 15) {
                        codeLens[idx++] = (uint8_t)sym;
                    } else if (sym == 16) {
                        if (idx == 0 || !br.EnsureBits(2)) return false;
                        int rep = (int)br.ReadBits(2) + 3;
                        uint8_t prev = codeLens[idx - 1];
                        while (rep-- > 0 && idx < totalCodes) codeLens[idx++] = prev;
                    } else if (sym == 17) {
                        if (!br.EnsureBits(3)) return false;
                        int rep = (int)br.ReadBits(3) + 3;
                        while (rep-- > 0 && idx < totalCodes) codeLens[idx++] = 0;
                    } else if (sym == 18) {
                        if (!br.EnsureBits(7)) return false;
                        int rep = (int)br.ReadBits(7) + 11;
                        while (rep-- > 0 && idx < totalCodes) codeLens[idx++] = 0;
                    } else {
                        return false;
                    }
                }
                if (!litLenTable.Build(codeLens.data(), hlit) ||
                    !distTable.Build(codeLens.data() + hlit, hdist)) return false;
            }

            while (true) {
                int sym = litLenTable.Decode(br);
                if (sym < 0) return false;
                if (sym < 256) {
                    out.push_back((uint8_t)sym);
                } else if (sym == 256) {
                    break;
                } else {
                    int lenIdx = sym - 257;
                    if (lenIdx < 0 || lenIdx >= 29) return false;
                    int extraL = kLenExtra[lenIdx];
                    int length = kLenBase[lenIdx] + (extraL > 0 ? (int)br.ReadBits(extraL) : 0);

                    int distSym = distTable.Decode(br);
                    if (distSym < 0 || distSym >= 30) return false;
                    int extraD = kDistExtra[distSym];
                    int dist = kDistBase[distSym] + (extraD > 0 ? (int)br.ReadBits(extraD) : 0);
                    if (dist <= 0 || (size_t)dist > out.size()) return false;

                    size_t copyFrom = out.size() - (size_t)dist;
                    for (int k = 0; k < length; ++k) {
                        out.push_back(out[copyFrom + k]);
                    }
                }
            }
        } else {
            return false;
        }
    }
    return true;
}

} // namespace

bool IsZipFilePath(const std::wstring& path) {
    if (path.size() < 4) return false;
    std::wstring ext = path.substr(path.size() - 4);
    for (wchar_t& ch : ext) ch = (wchar_t)towlower(ch);
    return ext == L".zip";
}

bool ListZipEntries(const std::wstring& zipPath, std::vector<ZipEntryInfo>& outEntries) {
    outEntries.clear();
    std::ifstream ifs(zipPath, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    std::streamoff fileSize = ifs.tellg();
    if (fileSize < 22) return false;

    size_t searchLen = (size_t)(std::min<std::streamoff>)(fileSize, 65558);
    std::vector<uint8_t> tail(searchLen);
    ifs.seekg(fileSize - (std::streamoff)searchLen, std::ios::beg);
    ifs.read(reinterpret_cast<char*>(tail.data()), searchLen);
    if (!ifs) return false;

    int eocdPos = -1;
    for (int i = (int)searchLen - 22; i >= 0; --i) {
        if (ReadU32LE(tail.data() + i) == 0x06054b50u) {
            eocdPos = i;
            break;
        }
    }
    if (eocdPos < 0) return false;

    uint16_t totalEntries = ReadU16LE(tail.data() + eocdPos + 10);
    uint32_t cdSize = ReadU32LE(tail.data() + eocdPos + 12);
    uint32_t cdOffset = ReadU32LE(tail.data() + eocdPos + 16);
    if ((std::streamoff)cdOffset + (std::streamoff)cdSize > fileSize) return false;

    std::vector<uint8_t> cd(cdSize);
    ifs.seekg(cdOffset, std::ios::beg);
    ifs.read(reinterpret_cast<char*>(cd.data()), cdSize);
    if (!ifs) return false;

    size_t pos = 0;
    for (uint16_t i = 0; i < totalEntries && pos + 46 <= cd.size(); ++i) {
        if (ReadU32LE(cd.data() + pos) != 0x02014b50u) break;
        uint16_t gpFlag = ReadU16LE(cd.data() + pos + 8);
        uint16_t method = ReadU16LE(cd.data() + pos + 10);
        uint32_t compSize = ReadU32LE(cd.data() + pos + 20);
        uint32_t uncompSize = ReadU32LE(cd.data() + pos + 24);
        uint16_t nameLen = ReadU16LE(cd.data() + pos + 28);
        uint16_t extraLen = ReadU16LE(cd.data() + pos + 30);
        uint16_t commentLen = ReadU16LE(cd.data() + pos + 32);
        uint32_t localOffset = ReadU32LE(cd.data() + pos + 42);

        if (pos + 46 + nameLen > cd.size()) break;
        bool isUtf8 = (gpFlag & 0x0800u) != 0;
        std::wstring relPath = DecodeZipFileName(reinterpret_cast<const char*>(cd.data() + pos + 46), nameLen, isUtf8);

        pos += 46 + nameLen + extraLen + commentLen;
        if (relPath.empty() || relPath.back() == L'/') continue;
        if (gpFlag & 0x0001u) continue; // encrypted entry skipped

        ZipEntryInfo info;
        info.relPath = std::move(relPath);
        info.compressionMethod = method;
        info.compressedSize = compSize;
        info.uncompressedSize = uncompSize;
        info.localHeaderOffset = localOffset;
        outEntries.push_back(std::move(info));
    }
    return true;
}

bool ReadZipEntryBytes(const std::wstring& zipPath, const ZipEntryInfo& entry, std::vector<uint8_t>& outData) {
    outData.clear();
    std::ifstream ifs(zipPath, std::ios::binary);
    if (!ifs) return false;

    ifs.seekg(entry.localHeaderOffset, std::ios::beg);
    uint8_t lhdr[30] = {};
    ifs.read(reinterpret_cast<char*>(lhdr), 30);
    if (!ifs || ReadU32LE(lhdr) != 0x04034b50u) return false;

    uint16_t nameLen = ReadU16LE(lhdr + 26);
    uint16_t extraLen = ReadU16LE(lhdr + 28);
    ifs.seekg((std::streamoff)nameLen + (std::streamoff)extraLen, std::ios::cur);
    if (!ifs) return false;

    if (entry.compressionMethod == 0) {
        outData.resize(entry.uncompressedSize);
        if (entry.uncompressedSize > 0) {
            ifs.read(reinterpret_cast<char*>(outData.data()), entry.uncompressedSize);
            if (!ifs) return false;
        }
        return true;
    } else if (entry.compressionMethod == 8) {
        std::vector<uint8_t> comp(entry.compressedSize);
        if (entry.compressedSize > 0) {
            ifs.read(reinterpret_cast<char*>(comp.data()), entry.compressedSize);
            if (!ifs) return false;
        }
        return InflateRaw(comp.data(), comp.size(), outData, entry.uncompressedSize);
    }
    return false;
}
