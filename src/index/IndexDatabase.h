#pragma once

#include "core/Types.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace el {

struct IndexStats
{
    uint64_t records = 0;
    uint64_t files = 0;
    uint64_t directories = 0;
    uint64_t symlinks = 0;
    uint64_t hidden = 0;
    uint64_t totalBytes = 0;
};

class IndexDatabase
{
public:
    IndexDatabase() = default;

    IndexDatabase(const IndexDatabase&) = delete;
    IndexDatabase& operator=(const IndexDatabase&) = delete;

    void appendBatch(std::vector<FileRecord>&& batch);
    bool upsert(FileRecord record);
    bool remove(const std::string& path);
    size_t removeUnder(const std::string& prefix);
    bool contains(const std::string& path) const;
    void clear();

    size_t size() const;
    IndexStats stats() const;

    template <typename Fn>
    void read(Fn&& fn) const
    {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        fn(static_cast<const std::vector<FileRecord>&>(records_));
    }

    bool save(const std::string& path) const;
    size_t load(const std::string& path);

private:
    void accountAdd(const FileRecord& record);
    void accountRemove(const FileRecord& record);
    void resetCounters();
    void rebuildPositionsLocked();

    mutable std::shared_mutex mutex_;
    std::vector<FileRecord> records_;
    std::unordered_map<std::string, uint32_t> positions_;

    std::atomic<uint64_t> files_ {0};
    std::atomic<uint64_t> directories_ {0};
    std::atomic<uint64_t> symlinks_ {0};
    std::atomic<uint64_t> hidden_ {0};
    std::atomic<uint64_t> totalBytes_ {0};
};

} // namespace el
