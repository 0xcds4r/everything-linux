#include "index/IndexDatabase.h"

#include "core/Logger.h"
#include "platform/Platform.h"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace el {
namespace {

constexpr char kMagic[8] = {'E', 'L', 'I', 'D', 'X', '0', '0', '1'};
constexpr uint32_t kVersion = 1;
constexpr uint64_t kMaxRecords = 20000000;
constexpr uint32_t kMaxPathLength = 1u << 20;

template <typename T>
bool writePod(std::ofstream& out, const T& value)
{
    out.write(reinterpret_cast<const char*>(&value), sizeof(T));
    return out.good();
}

template <typename T>
bool readPod(std::ifstream& in, T& value)
{
    in.read(reinterpret_cast<char*>(&value), sizeof(T));
    return in.good();
}

} // namespace

void IndexDatabase::appendBatch(std::vector<FileRecord>&& batch)
{
    if (batch.empty())
        return;

    std::unique_lock<std::shared_mutex> lock(mutex_);
    records_.reserve(records_.size() + batch.size());
    positions_.reserve(records_.size() + batch.size());

    for (auto& record : batch)
    {
        auto found = positions_.find(record.path);
        if (found != positions_.end())
        {
            FileRecord& existing = records_[found->second];
            accountRemove(existing);
            existing = std::move(record);
            accountAdd(existing);
            continue;
        }
        const uint32_t index = static_cast<uint32_t>(records_.size());
        positions_.emplace(record.path, index);
        accountAdd(record);
        records_.push_back(std::move(record));
    }
}

bool IndexDatabase::upsert(FileRecord record)
{
    std::unique_lock<std::shared_mutex> lock(mutex_);
    auto found = positions_.find(record.path);
    if (found != positions_.end())
    {
        FileRecord& existing = records_[found->second];
        accountRemove(existing);
        existing = std::move(record);
        accountAdd(existing);
        return false;
    }

    const uint32_t index = static_cast<uint32_t>(records_.size());
    positions_.emplace(record.path, index);
    accountAdd(record);
    records_.push_back(std::move(record));
    return true;
}

bool IndexDatabase::remove(const std::string& path)
{
    std::unique_lock<std::shared_mutex> lock(mutex_);
    auto found = positions_.find(path);
    if (found == positions_.end())
        return false;

    const uint32_t index = found->second;
    accountRemove(records_[index]);
    positions_.erase(found);

    const uint32_t last = static_cast<uint32_t>(records_.size() - 1);
    if (index != last)
    {
        records_[index] = std::move(records_[last]);
        positions_[records_[index].path] = index;
    }
    records_.pop_back();
    return true;
}

size_t IndexDatabase::removeUnder(const std::string& prefix)
{
    if (prefix.empty())
        return 0;
    std::unique_lock<std::shared_mutex> lock(mutex_);
    size_t removed = 0;
    size_t i = 0;
    const size_t prefixLength = prefix.size();
    while (i < records_.size())
    {
        const std::string& path = records_[i].path;
        const bool match = path == prefix ||
                           (path.size() > prefixLength && path.compare(0, prefixLength, prefix) == 0 &&
                            path[prefixLength] == '/');
        if (!match)
        {
            ++i;
            continue;
        }
        accountRemove(records_[i]);
        positions_.erase(path);
        const size_t last = records_.size() - 1;
        if (i != last)
        {
            records_[i] = std::move(records_[last]);
            positions_[records_[i].path] = static_cast<uint32_t>(i);
        }
        records_.pop_back();
        ++removed;
    }
    return removed;
}

bool IndexDatabase::contains(const std::string& path) const
{
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return positions_.find(path) != positions_.end();
}

void IndexDatabase::clear()
{
    std::unique_lock<std::shared_mutex> lock(mutex_);
    records_.clear();
    positions_.clear();
    resetCounters();
}

size_t IndexDatabase::size() const
{
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return records_.size();
}

IndexStats IndexDatabase::stats() const
{
    IndexStats value;
    value.records = files_.load() + directories_.load() + symlinks_.load();
    value.files = files_.load();
    value.directories = directories_.load();
    value.symlinks = symlinks_.load();
    value.hidden = hidden_.load();
    value.totalBytes = totalBytes_.load();
    return value;
}

bool IndexDatabase::save(const std::string& path) const
{
    std::shared_lock<std::shared_mutex> lock(mutex_);
    if (!platform::ensureDirectory(platform::parentPath(path)))
        return false;

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;

    out.write(kMagic, sizeof(kMagic));
    writePod(out, kVersion);
    const uint64_t count = records_.size();
    writePod(out, count);

    for (const auto& record : records_)
    {
        const uint32_t pathLength = static_cast<uint32_t>(record.path.size());
        writePod(out, pathLength);
        out.write(record.path.data(), pathLength);
        writePod(out, record.size);
        writePod(out, record.modified);
        const uint8_t kind = static_cast<uint8_t>(record.kind);
        writePod(out, kind);
        writePod(out, record.hidden);
    }
    return out.good();
}

size_t IndexDatabase::load(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return 0;

    char magic[sizeof(kMagic)] = {};
    in.read(magic, sizeof(magic));
    uint32_t version = 0;
    uint64_t count = 0;
    if (!in.good() || std::memcmp(magic, kMagic, sizeof(kMagic)) != 0 ||
        !readPod(in, version) || version != kVersion || !readPod(in, count) || count > kMaxRecords)
    {
        Logger::warn("Index cache is not usable: ", path);
        return 0;
    }

    std::vector<FileRecord> loaded;
    loaded.reserve(static_cast<size_t>(count));
    for (uint64_t i = 0; i < count; ++i)
    {
        uint32_t pathLength = 0;
        if (!readPod(in, pathLength) || pathLength == 0 || pathLength > kMaxPathLength)
        {
            Logger::warn("Index cache is corrupt at record ", i);
            return 0;
        }
        FileRecord record;
        record.path.resize(pathLength);
        in.read(record.path.data(), pathLength);
        uint8_t kind = 0;
        if (!in.good() || !readPod(in, record.size) || !readPod(in, record.modified) ||
            !readPod(in, kind) || !readPod(in, record.hidden))
        {
            Logger::warn("Index cache is truncated at record ", i);
            return 0;
        }
        record.kind = static_cast<EntryKind>(kind);
        record.refreshDerived();
        loaded.push_back(std::move(record));
    }

    {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        records_ = std::move(loaded);
        rebuildPositionsLocked();
        resetCounters();
        for (const auto& record : records_)
            accountAdd(record);
    }
    Logger::info("Loaded ", count, " records from ", path);
    return static_cast<size_t>(count);
}

void IndexDatabase::accountAdd(const FileRecord& record)
{
    switch (record.kind)
    {
    case EntryKind::Directory:
        directories_.fetch_add(1, std::memory_order_relaxed);
        break;
    case EntryKind::Symlink:
        symlinks_.fetch_add(1, std::memory_order_relaxed);
        break;
    case EntryKind::Regular:
        files_.fetch_add(1, std::memory_order_relaxed);
        totalBytes_.fetch_add(record.size, std::memory_order_relaxed);
        break;
    default:
        files_.fetch_add(1, std::memory_order_relaxed);
        break;
    }
    if (record.hidden)
        hidden_.fetch_add(1, std::memory_order_relaxed);
}

void IndexDatabase::accountRemove(const FileRecord& record)
{
    auto sub = [](std::atomic<uint64_t>& counter) {
        uint64_t current = counter.load(std::memory_order_relaxed);
        while (current > 0 && !counter.compare_exchange_weak(current, current - 1, std::memory_order_relaxed))
        {
        }
    };

    switch (record.kind)
    {
    case EntryKind::Directory:
        sub(directories_);
        break;
    case EntryKind::Symlink:
        sub(symlinks_);
        break;
    case EntryKind::Regular:
        sub(files_);
        if (record.size <= totalBytes_.load(std::memory_order_relaxed))
            totalBytes_.fetch_sub(record.size, std::memory_order_relaxed);
        break;
    default:
        sub(files_);
        break;
    }
    if (record.hidden)
        sub(hidden_);
}

void IndexDatabase::resetCounters()
{
    files_.store(0, std::memory_order_relaxed);
    directories_.store(0, std::memory_order_relaxed);
    symlinks_.store(0, std::memory_order_relaxed);
    hidden_.store(0, std::memory_order_relaxed);
    totalBytes_.store(0, std::memory_order_relaxed);
}

void IndexDatabase::rebuildPositionsLocked()
{
    positions_.clear();
    positions_.reserve(records_.size());
    for (size_t i = 0; i < records_.size(); ++i)
        positions_.emplace(records_[i].path, static_cast<uint32_t>(i));
}

} // namespace el
