#pragma once

#include "index/IndexService.h"
#include "search/Query.h"
#include "search/QueryParser.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace el {

class SearchController
{
public:
    SearchController(IndexService& index, Config& config);
    ~SearchController();

    SearchController(const SearchController&) = delete;
    SearchController& operator=(const SearchController&) = delete;

    void start();
    void stop();

    void submit(std::string text, const QueryOptions& options, bool immediate = false);
    void setSort(SortKey key, SortOrder order);
    void refresh();

    bool poll(SearchResponse& response, Query& query);
    bool isSearching() const { return searching_.load(std::memory_order_relaxed); }
    uint64_t generation() const { return requestGeneration_.load(std::memory_order_relaxed); }

private:
    void workerLoop();

    struct Request
    {
        std::string text;
        QueryOptions options;
        SortKey sortKey = SortKey::Name;
        SortOrder sortOrder = SortOrder::Ascending;
        uint32_t limit = 0;
    };

    IndexService& index_;
    Config& config_;

    std::thread worker_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool running_ = false;
    Request pending_;
    uint32_t debounceMs_ = 120;

    std::atomic<uint64_t> requestGeneration_ {0};
    std::atomic<uint64_t> completedGeneration_ {0};
    std::atomic<bool> searching_ {false};

    std::mutex resultMutex_;
    SearchResponse response_;
    Query lastQuery_;
    bool resultReady_ = false;
};

} // namespace el
