#include "DiffEngine.h"
#include <algorithm>
#include <map>
#include <unordered_map>
#include <cwctype>

namespace {

std::wstring TrimPath(const std::wstring& p) {
    size_t s = 0;
    while (s < p.size() && (iswspace(p[s]) || p[s] == L'"')) ++s;
    size_t e = p.size();
    while (e > s && (iswspace(p[e - 1]) || p[e - 1] == L'"')) --e;
    std::wstring out = p.substr(s, e - s);
    while (out.size() > 3 && (out.back() == L'\\' || out.back() == L'/')) {
        out.pop_back();
    }
    return out;
}

std::wstring ToLowerKey(const std::wstring& s) {
    std::wstring out = s;
    for (wchar_t& ch : out) ch = (wchar_t)towlower(ch);
    return out;
}

std::wstring FileNameOf(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? path : path.substr(pos + 1);
}

std::wstring NormalizeLineForCompare(const std::wstring& line, bool ignoreCase, bool ignoreWs) {
    if (!ignoreCase && !ignoreWs) return line;
    std::wstring out;
    out.reserve(line.size());
    for (wchar_t ch : line) {
        if (ignoreWs && iswspace(ch)) continue;
        out.push_back(ignoreCase ? (wchar_t)towlower(ch) : ch);
    }
    return out;
}

enum class TargetType { Invalid, SingleFile, Directory, ZipArchive };

TargetType ClassifyTarget(const std::wstring& path) {
    if (path.empty()) return TargetType::Invalid;
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return TargetType::Invalid;
    if (attr & FILE_ATTRIBUTE_DIRECTORY) return TargetType::Directory;
    if (IsZipFilePath(path)) return TargetType::ZipArchive;
    return TargetType::SingleFile;
}

void CollectDirFilesRecursive(
    const std::wstring& rootDir,
    const std::wstring& subRel,
    bool recursive,
    std::vector<FileSource>& outSources)
{
    std::wstring searchDir = rootDir;
    if (!subRel.empty()) {
        std::wstring winSub = subRel;
        for (wchar_t& c : winSub) if (c == L'/') c = L'\\';
        searchDir += L"\\" + winSub;
    }
    std::wstring pattern = searchDir + L"\\*";
    WIN32_FIND_DATAW fd = {};
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring rel = subRel.empty() ? fd.cFileName : (subRel + L"/" + fd.cFileName);
        std::wstring full = searchDir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (recursive) {
                CollectDirFilesRecursive(rootDir, rel, true, outSources);
            }
        } else {
            if (HasKnownBinaryExtension(fd.cFileName)) continue;
            FileSource fs;
            fs.kind = SourceKind::FileSystem;
            fs.containerPath = full;
            fs.entryRelPath = rel;
            fs.displayPath = full;
            LoadedTextFile probe = LoadTextFromSource(fs);
            if (probe.loaded && !probe.isBinary) {
                outSources.push_back(std::move(fs));
            }
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
}

void CollectTargetSources(const std::wstring& targetPath, bool includeSubfolders, std::vector<FileSource>& outSources) {
    outSources.clear();
    TargetType tt = ClassifyTarget(targetPath);
    if (tt == TargetType::SingleFile) {
        if (HasKnownBinaryExtension(targetPath)) return;
        FileSource fs;
        fs.kind = SourceKind::FileSystem;
        fs.containerPath = targetPath;
        fs.entryRelPath = FileNameOf(targetPath);
        fs.displayPath = targetPath;
        LoadedTextFile probe = LoadTextFromSource(fs);
        if (probe.loaded && !probe.isBinary) {
            outSources.push_back(std::move(fs));
        }
    } else if (tt == TargetType::Directory) {
        CollectDirFilesRecursive(targetPath, L"", includeSubfolders, outSources);
    } else if (tt == TargetType::ZipArchive) {
        std::vector<ZipEntryInfo> entries;
        if (ListZipEntries(targetPath, entries)) {
            for (const auto& ze : entries) {
                if (!includeSubfolders && ze.relPath.find(L'/') != std::wstring::npos) continue;
                if (HasKnownBinaryExtension(ze.relPath)) continue;
                FileSource fs;
                fs.kind = SourceKind::ZipEntry;
                fs.containerPath = targetPath;
                fs.entryRelPath = ze.relPath;
                fs.displayPath = targetPath + L" [" + ze.relPath + L"]";
                fs.zipInfo = ze;
                LoadedTextFile probe = LoadTextFromSource(fs);
                if (probe.loaded && !probe.isBinary) {
                    outSources.push_back(std::move(fs));
                }
            }
        }
    }
}

bool AreSourcesEqual(const FileSource& a, const FileSource& b, bool ignoreCase, bool ignoreWs) {
    LoadedTextFile fa = LoadTextFromSource(a);
    LoadedTextFile fb = LoadTextFromSource(b);
    if (!fa.loaded || !fb.loaded) return false;
    if (fa.lines.size() != fb.lines.size()) return false;
    for (size_t i = 0; i < fa.lines.size(); ++i) {
        if (NormalizeLineForCompare(fa.lines[i], ignoreCase, ignoreWs) !=
            NormalizeLineForCompare(fb.lines[i], ignoreCase, ignoreWs)) {
            return false;
        }
    }
    return true;
}

// Generic Myers O(ND) diff returning list of edit ops: 0 = Equal, -1 = Delete from A, +1 = Insert from B
template <typename Seq>
std::vector<int> MyersEditScriptSeq(const Seq& a, const Seq& b) {
    const int n = (int)a.size();
    const int m = (int)b.size();
    const int maxD = n + m;
    if (maxD == 0) return {};

    if (maxD > 25000) {
        int prefix = 0;
        while (prefix < n && prefix < m && a[prefix] == b[prefix]) ++prefix;
        int suffix = 0;
        while (suffix < (n - prefix) && suffix < (m - prefix) && a[n - 1 - suffix] == b[m - 1 - suffix]) ++suffix;
        std::vector<int> ops;
        ops.reserve(maxD);
        for (int i = 0; i < prefix; ++i) ops.push_back(0);
        for (int i = prefix; i < n - suffix; ++i) ops.push_back(-1);
        for (int j = prefix; j < m - suffix; ++j) ops.push_back(1);
        for (int i = 0; i < suffix; ++i) ops.push_back(0);
        return ops;
    }

    const int offset = maxD;
    std::vector<int> v(2 * maxD + 1, 0);
    std::vector<std::vector<int>> trace;

    bool found = false;
    for (int d = 0; d <= maxD && !found; ++d) {
        trace.push_back(v);
        for (int k = -d; k <= d; k += 2) {
            int x = 0;
            if (k == -d || (k != d && v[offset + k - 1] < v[offset + k + 1])) {
                x = v[offset + k + 1];
            } else {
                x = v[offset + k - 1] + 1;
            }
            int y = x - k;
            while (x < n && y < m && a[x] == b[y]) {
                ++x;
                ++y;
            }
            v[offset + k] = x;
            if (x >= n && y >= m) {
                found = true;
                break;
            }
        }
    }

    std::vector<int> revOps;
    int x = n;
    int y = m;
    for (int d = (int)trace.size() - 1; d >= 0; --d) {
        const auto& vd = trace[d];
        int k = x - y;
        int prevK = 0;
        if (k == -d || (k != d && vd[offset + k - 1] < vd[offset + k + 1])) {
            prevK = k + 1;
        } else {
            prevK = k - 1;
        }
        int prevX = vd[offset + prevK];
        int prevY = prevX - prevK;

        while (x > prevX && y > prevY) {
            revOps.push_back(0);
            --x;
            --y;
        }
        if (d > 0) {
            if (x == prevX) {
                revOps.push_back(1);
                --y;
            } else {
                revOps.push_back(-1);
                --x;
            }
        }
    }
    std::reverse(revOps.begin(), revOps.end());
    return revOps;
}

void ComputeInlineCharSpans(
    const std::wstring& leftText,
    const std::wstring& rightText,
    bool ignoreCase,
    std::vector<CharSpan>& outLeft,
    std::vector<CharSpan>& outRight)
{
    outLeft.clear();
    outRight.clear();

    const int n = (int)leftText.size();
    const int m = (int)rightText.size();
    const int maxLen = (std::max)(n, m);
    if (maxLen == 0) return;

    auto eqChar = [ignoreCase](wchar_t a, wchar_t b) {
        return ignoreCase ? (towlower(a) == towlower(b)) : (a == b);
    };

    int prefix = 0;
    while (prefix < n && prefix < m && eqChar(leftText[prefix], rightText[prefix])) {
        ++prefix;
    }

    int suffix = 0;
    while (suffix < (n - prefix) && suffix < (m - prefix) &&
           eqChar(leftText[n - 1 - suffix], rightText[m - 1 - suffix])) {
        ++suffix;
    }

    int midLenL = n - prefix - suffix;
    int midLenR = m - prefix - suffix;
    if (midLenL <= 0 && midLenR <= 0) return;

    // Only apply inline character highlight when part of the line matches (partially different line)
    if (midLenL <= 0 || midLenR <= 0) {
        int common = prefix + suffix;
        if (common <= 0 || common * 4 < maxLen) return;
        if (midLenL > 0) outLeft.push_back({ prefix, midLenL });
        if (midLenR > 0) outRight.push_back({ prefix, midLenR });
        return;
    }

    if (midLenL + midLenR > 800) {
        int common = prefix + suffix;
        if (common <= 0 || common * 4 < maxLen) return;
        outLeft.push_back({ prefix, midLenL });
        outRight.push_back({ prefix, midLenR });
        return;
    }

    std::wstring subL = leftText.substr(prefix, midLenL);
    std::wstring subR = rightText.substr(prefix, midLenR);
    if (ignoreCase) {
        for (wchar_t& c : subL) c = (wchar_t)towlower(c);
        for (wchar_t& c : subR) c = (wchar_t)towlower(c);
    }

    std::vector<int> ops = MyersEditScriptSeq(subL, subR);
    int matched = prefix + suffix;
    for (int op : ops) {
        if (op == 0) ++matched;
    }
    // Skip inline highlight if lines are completely unrelated (< 25% common characters)
    if (matched <= 0 || matched * 4 < maxLen) return;

    int li = prefix;
    int ri = prefix;
    int curLStart = -1, curLLen = 0;
    int curRStart = -1, curRLen = 0;

    auto flushSpans = [&]() {
        if (curLLen > 0) {
            outLeft.push_back({ curLStart, curLLen });
            curLStart = -1;
            curLLen = 0;
        }
        if (curRLen > 0) {
            outRight.push_back({ curRStart, curRLen });
            curRStart = -1;
            curRLen = 0;
        }
    };

    for (int op : ops) {
        if (op == 0) {
            flushSpans();
            ++li;
            ++ri;
        } else if (op == -1) {
            if (curLLen == 0) curLStart = li;
            ++curLLen;
            ++li;
        } else {
            if (curRLen == 0) curRStart = ri;
            ++curRLen;
            ++ri;
        }
    }
    flushSpans();
}

} // namespace

std::vector<DiffFileItem> ScanCompareTargets(
    const std::wstring& rawLeftTarget,
    const std::wstring& rawRightTarget,
    bool includeSubfolders,
    bool ignoreCase,
    bool ignoreWhitespace,
    bool compareByFileNameOnly)
{
    std::wstring leftTarget = TrimPath(rawLeftTarget);
    std::wstring rightTarget = TrimPath(rawRightTarget);

    TargetType lt = ClassifyTarget(leftTarget);
    TargetType rt = ClassifyTarget(rightTarget);

    std::vector<FileSource> leftSources, rightSources;
    CollectTargetSources(leftTarget, includeSubfolders, leftSources);
    CollectTargetSources(rightTarget, includeSubfolders, rightSources);

    std::vector<DiffFileItem> results;

    // If both inputs are explicit single files, compare them directly even if filenames differ
    if (lt == TargetType::SingleFile && rt == TargetType::SingleFile &&
        leftSources.size() == 1 && rightSources.size() == 1)
    {
        DiffFileItem item;
        item.leftSource = leftSources[0];
        item.rightSource = rightSources[0];
        if (_wcsicmp(item.leftSource.entryRelPath.c_str(), item.rightSource.entryRelPath.c_str()) == 0) {
            item.relPath = item.leftSource.entryRelPath;
        } else {
            item.relPath = item.leftSource.entryRelPath + L"  <->  " + item.rightSource.entryRelPath;
        }
        item.status = AreSourcesEqual(item.leftSource, item.rightSource, ignoreCase, ignoreWhitespace)
            ? FileDiffStatus::Same : FileDiffStatus::Modified;
        results.push_back(std::move(item));
        return results;
    }

    if (compareByFileNameOnly) {
        std::map<std::wstring, std::vector<FileSource>> leftByName;
        std::map<std::wstring, std::vector<FileSource>> rightByName;
        for (auto& ls : leftSources) {
            std::wstring key = ToLowerKey(FileNameOf(ls.entryRelPath));
            leftByName[key].push_back(std::move(ls));
        }
        for (auto& rs : rightSources) {
            std::wstring key = ToLowerKey(FileNameOf(rs.entryRelPath));
            rightByName[key].push_back(std::move(rs));
        }

        std::map<std::wstring, bool> allKeys;
        for (const auto& kv : leftByName) allKeys[kv.first] = true;
        for (const auto& kv : rightByName) allKeys[kv.first] = true;

        for (const auto& kv : allKeys) {
            auto& lVec = leftByName[kv.first];
            auto& rVec = rightByName[kv.first];
            size_t count = (std::max)(lVec.size(), rVec.size());
            for (size_t i = 0; i < count; ++i) {
                DiffFileItem item;
                if (i < lVec.size()) item.leftSource = std::move(lVec[i]);
                if (i < rVec.size()) item.rightSource = std::move(rVec[i]);

                const std::wstring& refRel = item.leftSource.Exists()
                    ? item.leftSource.entryRelPath
                    : item.rightSource.entryRelPath;
                item.relPath = (count > 1) ? refRel : FileNameOf(refRel);

                if (item.leftSource.Exists() && item.rightSource.Exists()) {
                    item.status = AreSourcesEqual(item.leftSource, item.rightSource, ignoreCase, ignoreWhitespace)
                        ? FileDiffStatus::Same : FileDiffStatus::Modified;
                } else if (item.leftSource.Exists()) {
                    item.status = FileDiffStatus::LeftOnly;
                } else {
                    item.status = FileDiffStatus::RightOnly;
                }
                results.push_back(std::move(item));
            }
        }
        return results;
    }

    std::map<std::wstring, DiffFileItem> merged;
    for (auto& ls : leftSources) {
        std::wstring key = ToLowerKey(ls.entryRelPath);
        auto& item = merged[key];
        if (item.relPath.empty()) item.relPath = ls.entryRelPath;
        item.leftSource = std::move(ls);
    }
    for (auto& rs : rightSources) {
        std::wstring key = ToLowerKey(rs.entryRelPath);
        auto& item = merged[key];
        if (item.relPath.empty()) item.relPath = rs.entryRelPath;
        item.rightSource = std::move(rs);
    }

    results.reserve(merged.size());
    for (auto& kv : merged) {
        DiffFileItem& item = kv.second;
        if (item.leftSource.Exists() && item.rightSource.Exists()) {
            item.status = AreSourcesEqual(item.leftSource, item.rightSource, ignoreCase, ignoreWhitespace)
                ? FileDiffStatus::Same : FileDiffStatus::Modified;
        } else if (item.leftSource.Exists()) {
            item.status = FileDiffStatus::LeftOnly;
        } else {
            item.status = FileDiffStatus::RightOnly;
        }
        results.push_back(std::move(item));
    }

    return results;
}

SideBySideDiffResult ComputeSideBySideDiff(
    const std::vector<std::wstring>& leftLines,
    const std::vector<std::wstring>& rightLines,
    bool rightFileExists,
    bool leftFileExists,
    bool ignoreCase,
    bool ignoreWhitespace)
{
    SideBySideDiffResult res;

    if (!leftFileExists && !rightFileExists) return res;

    if (leftFileExists && !rightFileExists) {
        res.rows.reserve(leftLines.size());
        for (size_t i = 0; i < leftLines.size(); ++i) {
            DiffAlignedRow row;
            row.leftLineNum = (int)i + 1;
            row.rightLineNum = -1;
            row.leftText = leftLines[i];
            row.kind = DiffRowKind::Deleted;
            res.rows.push_back(std::move(row));
            ++res.deletedCount;
        }
        if (!res.rows.empty()) res.hunkStartRows.push_back(0);
        return res;
    }

    if (!leftFileExists && rightFileExists) {
        res.rows.reserve(rightLines.size());
        for (size_t i = 0; i < rightLines.size(); ++i) {
            DiffAlignedRow row;
            row.leftLineNum = -1;
            row.rightLineNum = (int)i + 1;
            row.rightText = rightLines[i];
            row.kind = DiffRowKind::Added;
            res.rows.push_back(std::move(row));
            ++res.addedCount;
        }
        if (!res.rows.empty()) res.hunkStartRows.push_back(0);
        return res;
    }

    std::vector<std::wstring> normA(leftLines.size()), normB(rightLines.size());
    for (size_t i = 0; i < leftLines.size(); ++i) {
        normA[i] = NormalizeLineForCompare(leftLines[i], ignoreCase, ignoreWhitespace);
    }
    for (size_t i = 0; i < rightLines.size(); ++i) {
        normB[i] = NormalizeLineForCompare(rightLines[i], ignoreCase, ignoreWhitespace);
    }

    std::vector<int> ops = MyersEditScriptSeq(normA, normB);
    int li = 0, ri = 0;
    size_t idx = 0;
    while (idx < ops.size()) {
        if (ops[idx] == 0) {
            DiffAlignedRow row;
            row.leftLineNum = li + 1;
            row.rightLineNum = ri + 1;
            row.leftText = leftLines[li];
            row.rightText = rightLines[ri];
            row.kind = DiffRowKind::Equal;
            res.rows.push_back(std::move(row));
            ++li;
            ++ri;
            ++idx;
        } else {
            int hunkRow = (int)res.rows.size();
            res.hunkStartRows.push_back(hunkRow);

            int delCount = 0;
            int insCount = 0;
            while (idx < ops.size() && ops[idx] != 0) {
                if (ops[idx] == -1) ++delCount;
                else ++insCount;
                ++idx;
            }

            int paired = (std::min)(delCount, insCount);
            for (int k = 0; k < paired; ++k) {
                DiffAlignedRow row;
                row.leftLineNum = li + 1;
                row.rightLineNum = ri + 1;
                row.leftText = leftLines[li++];
                row.rightText = rightLines[ri++];
                row.kind = DiffRowKind::Modified;
                ComputeInlineCharSpans(row.leftText, row.rightText, ignoreCase,
                    row.leftChangedSpans, row.rightChangedSpans);
                res.rows.push_back(std::move(row));
                ++res.modifiedCount;
            }
            for (int k = paired; k < delCount; ++k) {
                DiffAlignedRow row;
                row.leftLineNum = li + 1;
                row.rightLineNum = -1;
                row.leftText = leftLines[li++];
                row.kind = DiffRowKind::Deleted;
                res.rows.push_back(std::move(row));
                ++res.deletedCount;
            }
            for (int k = paired; k < insCount; ++k) {
                DiffAlignedRow row;
                row.leftLineNum = -1;
                row.rightLineNum = ri + 1;
                row.rightText = rightLines[ri++];
                row.kind = DiffRowKind::Added;
                res.rows.push_back(std::move(row));
                ++res.addedCount;
            }
        }
    }

    return res;
}
