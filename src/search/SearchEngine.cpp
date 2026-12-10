#include "search/SearchEngine.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace el {
namespace {

constexpr uint32_t kUnlimitedCap = 1000000;
constexpr size_t kSmallDataset = 8192;

uint32_t effectiveLimit(uint32_t requested, uint32_t queryLimit)
{
    uint32_t limit = requested;
    if (queryLimit > 0 && (limit == 0 || queryLimit < limit))
        limit = queryLimit;
    if (limit == 0)
        limit = kUnlimitedCap;
    return std::min(limit, kUnlimitedCap);
}

} // namespace

SearchResponse SearchEngine::execute(const std::vector<FileRecord>& records,
                                     const Query& query,
                                     uint32_t requestedLimit,
                                     SortKey sortKey,
                                     SortOrder sortOrder)
{
    const auto started = std::chrono::steady_clock::now();
    SearchResponse response;
    response.scanned = records.size();

    if (!query.valid)
    {
        response.elapsedUs = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - started)
                .count());
        return response;
    }

    unsigned threads = std::thread::hardware_concurrency();
    if (threads == 0)
        threads = 4;
    threads = std::min<unsigned>(threads, 16u);
    if (records.size() < kSmallDataset)
        threads = 1;

    std::vector<std::vector<uint32_t>> parts(threads);
    std::vector<std::thread> workers;
    workers.reserve(threads > 1 ? threads - 1 : 0);

    const size_t chunk = (records.size() + threads - 1) / threads;
    auto runRange = [&](unsigned index) {
        const size_t begin = index * chunk;
        const size_t end = std::min(records.size(), begin + chunk);
        auto& out = parts[index];
        out.reserve((end - begin) / 16 + 16);
        for (size_t i = begin; i < end; ++i)
        {
            if (query.matches(records[i]))
                out.push_back(static_cast<uint32_t>(i));
        }
    };

    for (unsigned i = 0; i < threads; ++i)
    {
        if (i + 1 == threads)
            runRange(i);
        else
            workers.emplace_back(runRange, i);
    }
    for (auto& worker : workers)
    {
        if (worker.joinable())
            worker.join();
    }

    size_t total = 0;
    for (const auto& part : parts)
        total += part.size();
    response.totalMatches = total;

    const uint32_t limit = effectiveLimit(requestedLimit, query.limit);
    response.truncated = total > limit;

    std::vector<uint32_t> merged;
    merged.reserve(total);
    for (auto& part : parts)
        merged.insert(merged.end(), part.begin(), part.end());

    auto predicate = [&](uint32_t a, uint32_t b) {
        return lessThan(records[a], records[b], sortKey, sortOrder);
    };

    if (merged.size() > limit)
    {
        std::nth_element(merged.begin(), merged.begin() + limit, merged.end(), predicate);
        merged.resize(limit);
    }
    std::sort(merged.begin(), merged.end(), predicate);

    response.records.reserve(merged.size());
    for (uint32_t index : merged)
        response.records.push_back(records[index]);
    response.elapsedUs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - started)
            .count());
    return response;
}

int SearchEngine::comparePrimary(const FileRecord& a, const FileRecord& b, SortKey key)
{
    switch (key)
    {
    case SortKey::Name:
        return compareIgnoreCase(a.name(), b.name());
    case SortKey::Path:
        return compareIgnoreCase(a.path, b.path);
    case SortKey::Size:
        return a.size == b.size ? 0 : (a.size < b.size ? -1 : 1);
    case SortKey::Modified:
        return a.modified == b.modified ? 0 : (a.modified < b.modified ? -1 : 1);
    case SortKey::Extension:
        return compareIgnoreCase(a.extension(), b.extension());
    case SortKey::Kind:
        return static_cast<int>(a.kind) == static_cast<int>(b.kind)
                   ? 0
                   : (a.kind < b.kind ? -1 : 1);
    }
    return 0;
}

bool SearchEngine::lessThan(const FileRecord& a, const FileRecord& b, SortKey key, SortOrder order)
{
    int result = comparePrimary(a, b, key);
    if (result == 0 && key != SortKey::Path)
        result = compareIgnoreCase(a.path, b.path);
    if (result == 0)
        return false;
    return order == SortOrder::Ascending ? result < 0 : result > 0;
}

} // namespace el
