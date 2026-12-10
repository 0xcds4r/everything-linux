#include "app/SearchController.h"

#include "search/SearchEngine.h"

#include <chrono>

namespace el {

SearchController::SearchController(IndexService& index, Config& config)
    : index_(index)
    , config_(config)
{
}

SearchController::~SearchController()
{
    stop();
}

void SearchController::start()
{
    if (running_)
        return;
    running_ = true;
    worker_ = std::thread(&SearchController::workerLoop, this);
}

void SearchController::stop()
{
    if (!running_)
        return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
    }
    cv_.notify_all();
    if (worker_.joinable())
        worker_.join();
}

void SearchController::submit(std::string text, const QueryOptions& options, bool immediate)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_.text = std::move(text);
        pending_.options = options;
        pending_.sortKey = config_.sortKey;
        pending_.sortOrder = config_.sortOrder;
        pending_.limit = config_.maxResults;
        debounceMs_ = immediate ? 0 : config_.debounceMs;
    }
    requestGeneration_.fetch_add(1, std::memory_order_relaxed);
    cv_.notify_one();
}

void SearchController::setSort(SortKey key, SortOrder order)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        config_.sortKey = key;
        config_.sortOrder = order;
        pending_.sortKey = key;
        pending_.sortOrder = order;
        pending_.limit = config_.maxResults;
        debounceMs_ = 0;
    }
    requestGeneration_.fetch_add(1, std::memory_order_relaxed);
    cv_.notify_one();
}

void SearchController::refresh()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_.sortKey = config_.sortKey;
        pending_.sortOrder = config_.sortOrder;
        pending_.limit = config_.maxResults;
        debounceMs_ = 0;
    }
    requestGeneration_.fetch_add(1, std::memory_order_relaxed);
    cv_.notify_one();
}

void SearchController::workerLoop()
{
    while (true)
    {
        uint64_t target = 0;
        uint32_t debounce = 0;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [&] {
                return !running_ ||
                       requestGeneration_.load(std::memory_order_relaxed) !=
                           completedGeneration_.load(std::memory_order_relaxed);
            });
            if (!running_)
                break;
            target = requestGeneration_.load(std::memory_order_relaxed);
            debounce = debounceMs_;
        }

        // Wait for a quiet period so typing does not queue one query per key.
        while (debounce > 0 && running_)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(debounce));
            if (requestGeneration_.load(std::memory_order_relaxed) != target)
            {
                target = requestGeneration_.load(std::memory_order_relaxed);
                continue;
            }
            break;
        }
        if (!running_)
            break;

        Request request;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (requestGeneration_.load(std::memory_order_relaxed) != target)
                continue;
            request = pending_;
        }

        searching_.store(true, std::memory_order_relaxed);
        Query query = QueryParser::parse(request.text, request.options);
        SearchResponse response;
        if (query.valid)
        {
            index_.database().read([&](const std::vector<FileRecord>& records) {
                response = SearchEngine::execute(
                    records, query, request.limit, request.sortKey, request.sortOrder);
            });
        }
        response.generation = target;

        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            if (requestGeneration_.load(std::memory_order_relaxed) == target)
            {
                response_ = std::move(response);
                lastQuery_ = std::move(query);
                resultReady_ = true;
            }
        }
        completedGeneration_.store(target, std::memory_order_relaxed);
        searching_.store(false, std::memory_order_relaxed);
    }
}

bool SearchController::poll(SearchResponse& response, Query& query)
{
    std::lock_guard<std::mutex> lock(resultMutex_);
    if (!resultReady_)
        return false;
    response = std::move(response_);
    query = std::move(lastQuery_);
    response_.clear();
    resultReady_ = false;
    return true;
}

} // namespace el
