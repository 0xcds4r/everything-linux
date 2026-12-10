#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace el {

enum class EntryKind : uint8_t
{
    Regular = 0,
    Directory = 1,
    Symlink = 2,
    Other = 3
};

enum class SortKey : uint8_t
{
    Name = 0,
    Path,
    Size,
    Modified,
    Extension,
    Kind
};

enum class SortOrder : uint8_t
{
    Ascending = 0,
    Descending
};

enum class ChangeType : uint8_t
{
    Created = 0,
    Modified,
    Removed,
    Overflow
};

struct FileChange
{
    ChangeType type = ChangeType::Modified;
    std::string path;
    EntryKind kind = EntryKind::Other;
};

// Compact, immutable-once-created record. `lowerPath` is kept alongside the
// original path so case-insensitive matching never allocates during a query.
struct FileRecord
{
    std::string path;
    std::string lowerPath;
    uint32_t nameOffset = 0;
    uint64_t size = 0;
    int64_t modified = 0;
    EntryKind kind = EntryKind::Other;
    uint8_t hidden = 0;
    uint8_t reserved[7] = {};

    FileRecord() = default;

    FileRecord(std::string p, uint64_t s, int64_t m, EntryKind k)
        : path(std::move(p))
        , size(s)
        , modified(m)
        , kind(k)
    {
        refreshDerived();
    }

    std::string_view name() const noexcept
    {
        return std::string_view(path).substr(nameOffset);
    }

    std::string_view lowerName() const noexcept
    {
        return std::string_view(lowerPath).substr(nameOffset);
    }

    std::string_view parentPath() const noexcept
    {
        if (nameOffset == 0)
            return {};
        const size_t end = nameOffset > 0 ? nameOffset - 1 : 0;
        return std::string_view(path).substr(0, end);
    }

    std::string_view extension() const noexcept
    {
        const std::string_view n = name();
        const size_t dot = n.find_last_of('.');
        if (dot == std::string_view::npos || dot == 0 || dot + 1 >= n.size())
            return {};
        return n.substr(dot + 1);
    }

    std::string_view lowerExtension() const noexcept
    {
        const std::string_view n = lowerName();
        const size_t dot = n.find_last_of('.');
        if (dot == std::string_view::npos || dot == 0 || dot + 1 >= n.size())
            return {};
        return n.substr(dot + 1);
    }

    bool isDirectory() const noexcept { return kind == EntryKind::Directory; }
    bool isFile() const noexcept { return kind == EntryKind::Regular; }
    bool isSymlink() const noexcept { return kind == EntryKind::Symlink; }

    void refreshDerived()
    {
        nameOffset = static_cast<uint32_t>(path.find_last_of('/'));
        nameOffset = nameOffset == std::string::npos ? 0 : nameOffset + 1;
        lowerPath = toLowerAscii(path);
        hidden = isHiddenName(std::string_view(lowerPath).substr(nameOffset)) ? 1 : 0;
    }

    static FileRecord make(const std::string& p, uint64_t s, int64_t m, EntryKind k)
    {
        return FileRecord(p, s, m, k);
    }

    static bool isHiddenName(std::string_view n) noexcept
    {
        return !n.empty() && n.front() == '.';
    }

    // ASCII-only lowering keeps UTF-8 byte sequences intact. That is enough for
    // path comparisons and never re-encodes anything, so it is allocation-free
    // when the input is already lower case (SSO included).
    static std::string toLowerAscii(std::string_view input)
    {
        std::string out;
        out.resize(input.size());
        for (size_t i = 0; i < input.size(); ++i)
        {
            const unsigned char c = static_cast<unsigned char>(input[i]);
            out[i] = static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
        }
        return out;
    }
};

struct SearchResponse
{
    std::vector<FileRecord> records;
    uint64_t totalMatches = 0;
    uint64_t scanned = 0;
    uint64_t elapsedUs = 0;
    bool truncated = false;
    uint64_t generation = 0;

    void clear()
    {
        records.clear();
        totalMatches = 0;
        scanned = 0;
        elapsedUs = 0;
        truncated = false;
        generation = 0;
    }
};

inline int64_t nowUnixSeconds()
{
    return static_cast<int64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
}

inline int compareIgnoreCase(std::string_view a, std::string_view b) noexcept
{
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i)
    {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb + ('a' - 'A'));
        if (ca != cb)
            return ca < cb ? -1 : 1;
    }
    if (a.size() == b.size())
        return 0;
    return a.size() < b.size() ? -1 : 1;
}

} // namespace el
