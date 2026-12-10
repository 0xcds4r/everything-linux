#include "index/VolumeScanner.h"

#include "core/Logger.h"
#include "platform/Platform.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <thread>
#include <sys/stat.h>

namespace fs = std::filesystem;

namespace el {

void VolumeScanner::scan(const std::vector<std::string>& roots,
                         const ExclusionRules& exclusions,
                         ScanCallbacks callbacks)
{
    cancel_.store(false, std::memory_order_relaxed);
    running_.store(true, std::memory_order_relaxed);

    std::atomic<uint64_t> recordCount {0};
    std::atomic<uint64_t> directoryCount {0};
    std::atomic<uint64_t> byteCount {0};

    std::deque<std::string> queue;
    std::mutex queueMutex;
    std::condition_variable queueCv;
    size_t activeWorkers = 0;
    bool finished = false;
    std::mutex batchMutex;

    auto pushDirectory = [&](std::string path) {
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            queue.push_back(std::move(path));
        }
        queueCv.notify_one();
    };

    std::vector<std::string> initial;
    initial.reserve(roots.size());
    for (const auto& root : roots)
    {
        if (cancel_.load(std::memory_order_relaxed))
            break;
        if (platform::isDirectory(root))
        {
            initial.push_back(root);
            directoryCount.fetch_add(1, std::memory_order_relaxed);
        }
        else if (platform::isRegularFile(root))
        {
            std::vector<FileRecord> batch;
            struct stat st {};
            if (::lstat(root.c_str(), &st) == 0)
                batch.emplace_back(root, static_cast<uint64_t>(st.st_size), st.st_mtime, EntryKind::Regular);
            if (!batch.empty())
            {
                recordCount.fetch_add(batch.size(), std::memory_order_relaxed);
                byteCount.fetch_add(batch.front().size, std::memory_order_relaxed);
                if (callbacks.onBatch)
                {
                    std::lock_guard<std::mutex> lock(batchMutex);
                    callbacks.onBatch(std::move(batch));
                }
            }
        }
    }

    for (auto& root : initial)
        queue.push_back(root);

    {
        std::lock_guard<std::mutex> lock(queueMutex);
        if (queue.empty())
            finished = true;
    }
    queueCv.notify_all();

    auto flushBatch = [&](std::vector<FileRecord>& batch, size_t& pendingBytes) {
        if (batch.empty())
            return;
        recordCount.fetch_add(batch.size(), std::memory_order_relaxed);
        byteCount.fetch_add(pendingBytes, std::memory_order_relaxed);
        pendingBytes = 0;
        if (callbacks.onBatch)
        {
            std::lock_guard<std::mutex> lock(batchMutex);
            callbacks.onBatch(std::move(batch));
        }
        batch.clear();
    };

    unsigned threads = std::thread::hardware_concurrency();
    if (threads == 0)
        threads = 4;
    threads = std::min(threads, 16u);
    if (initial.empty() && queue.empty())
        threads = 1;

    auto worker = [&]() {
        std::vector<FileRecord> batch;
        batch.reserve(2048);
        size_t pendingBytes = 0;

        while (true)
        {
            if (cancel_.load(std::memory_order_relaxed))
                break;

            std::string directory;
            {
                std::unique_lock<std::mutex> lock(queueMutex);
                queueCv.wait(lock, [&] {
                    return finished || !queue.empty() || cancel_.load(std::memory_order_relaxed);
                });
                if (finished || cancel_.load(std::memory_order_relaxed))
                    break;
                if (queue.empty())
                    continue;
                directory = std::move(queue.front());
                queue.pop_front();
                ++activeWorkers;
            }

            std::error_code ec;
            fs::directory_iterator it(directory, fs::directory_options::skip_permission_denied, ec);
            if (!ec)
            {
                const fs::directory_iterator end;
                while (!cancel_.load(std::memory_order_relaxed) && it != end)
                {
                    const fs::directory_entry& entry = *it;
                    const std::string full = entry.path().string();
                    const std::string name = entry.path().filename().string();

                    if (!exclusions.excludes(full, name))
                    {
                        std::error_code statusError;
                        const fs::file_status status = entry.symlink_status(statusError);
                        if (!statusError)
                        {
                            if (fs::is_directory(status))
                            {
                                pushDirectory(full);
                                directoryCount.fetch_add(1, std::memory_order_relaxed);
                            }
                            else if (fs::is_regular_file(status) || fs::is_symlink(status) ||
                                     fs::is_other(status))
                            {
                                struct stat st {};
                                if (::lstat(full.c_str(), &st) == 0)
                                {
                                    EntryKind kind = EntryKind::Other;
                                    if (fs::is_regular_file(status))
                                        kind = EntryKind::Regular;
                                    else if (fs::is_symlink(status))
                                        kind = EntryKind::Symlink;

                                    const uint64_t size = kind == EntryKind::Regular
                                                              ? static_cast<uint64_t>(st.st_size)
                                                              : 0;
                                    batch.emplace_back(full, size, st.st_mtime, kind);
                                    if (kind == EntryKind::Regular)
                                        pendingBytes += size;
                                    if (batch.size() >= 2048)
                                        flushBatch(batch, pendingBytes);
                                }
                            }
                        }
                    }

                    it.increment(ec);
                    if (ec)
                    {
                        ec.clear();
                        break;
                    }
                }
            }

            {
                std::lock_guard<std::mutex> lock(queueMutex);
                --activeWorkers;
                if (queue.empty() && activeWorkers == 0)
                {
                    finished = true;
                    queueCv.notify_all();
                }
                else if (!queue.empty())
                {
                    queueCv.notify_all();
                }
            }
            flushBatch(batch, pendingBytes);
        }
        flushBatch(batch, pendingBytes);
    };

    std::atomic<bool> reporterDone {false};
    std::thread reporter([&] {
        while (!reporterDone.load(std::memory_order_relaxed))
        {
            if (callbacks.onProgress)
            {
                ScanProgress progress;
                progress.records = recordCount.load(std::memory_order_relaxed);
                progress.directories = directoryCount.load(std::memory_order_relaxed);
                progress.bytes = byteCount.load(std::memory_order_relaxed);
                progress.finished = false;
                progress.cancelled = cancel_.load(std::memory_order_relaxed);
                callbacks.onProgress(progress);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        }
    });

    std::vector<std::thread> workers;
    const size_t workerCount = queue.empty() ? 1 : threads;
    for (size_t i = 0; i < workerCount; ++i)
        workers.emplace_back(worker);
    for (auto& thread : workers)
    {
        if (thread.joinable())
            thread.join();
    }

    reporterDone.store(true, std::memory_order_relaxed);
    if (reporter.joinable())
        reporter.join();

    if (callbacks.onProgress)
    {
        ScanProgress progress;
        progress.records = recordCount.load(std::memory_order_relaxed);
        progress.directories = directoryCount.load(std::memory_order_relaxed);
        progress.bytes = byteCount.load(std::memory_order_relaxed);
        progress.finished = true;
        progress.cancelled = cancel_.load(std::memory_order_relaxed);
        callbacks.onProgress(progress);
    }

    running_.store(false, std::memory_order_relaxed);
    Logger::info("Scan finished: ", recordCount.load(), " records, ",
                 directoryCount.load(), " directories");
}

} // namespace el
