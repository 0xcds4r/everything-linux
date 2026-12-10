#pragma once

#include "core/Config.h"
#include "core/Types.h"

#include <atomic>
#include <functional>
#include <vector>

namespace el {

struct ScanProgress
{
    uint64_t records = 0;
    uint64_t directories = 0;
    uint64_t bytes = 0;
    bool finished = false;
    bool cancelled = false;
};

struct ScanCallbacks
{
    std::function<void(std::vector<FileRecord>&&)> onBatch;
    std::function<void(const ScanProgress&)> onProgress;
    std::function<bool()> isCancelled;
};

class VolumeScanner
{
public:
    void scan(const std::vector<std::string>& roots,
              const ExclusionRules& exclusions,
              ScanCallbacks callbacks);

    void cancel() { cancel_.store(true, std::memory_order_relaxed); }
    bool isRunning() const { return running_.load(std::memory_order_relaxed); }

private:
    std::atomic<bool> cancel_ {false};
    std::atomic<bool> running_ {false};
};

} // namespace el
