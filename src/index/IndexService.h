#pragma once

#include "core/Config.h"
#include "index/FileMonitor.h"
#include "index/IndexDatabase.h"
#include "index/VolumeScanner.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace el {

class IndexService
{
public:
    enum class Phase
    {
        Idle = 0,
        Loading,
        Scanning,
        Ready,
        Stopped
    };

    struct Status
    {
        Phase phase = Phase::Idle;
        uint64_t records = 0;
        uint64_t files = 0;
        uint64_t directories = 0;
        uint64_t totalBytes = 0;
        uint64_t scannedRecords = 0;
        uint64_t scannedDirectories = 0;
        bool scanning = false;
        bool monitorActive = false;
        std::string message;
    };

    explicit IndexService(Config& config);
    ~IndexService();

    IndexService(const IndexService&) = delete;
    IndexService& operator=(const IndexService&) = delete;

    void initialize();
    void startScan(bool clearDatabase);
    void requestRescan() { rescanRequested_.store(true, std::memory_order_relaxed); }
    void tick();
    void restart();
    void shutdown();

    IndexDatabase& database() { return database_; }
    const IndexDatabase& database() const { return database_; }
    Config& config() { return config_; }

    Status status() const;
    bool isScanning() const { return scanning_.load(std::memory_order_relaxed); }

private:
    void scanThreadMain(bool clearDatabase);
    void applyChanges(std::vector<FileChange>&& changes);
    void setMessage(const std::string& message);
    void startMonitor();

    Config& config_;
    IndexDatabase database_;
    VolumeScanner scanner_;
    FileMonitor monitor_;

    std::thread scanThread_;
    std::atomic<bool> scanning_ {false};
    std::atomic<bool> stop_ {false};
    std::atomic<bool> rescanRequested_ {false};
    std::atomic<uint64_t> scannedRecords_ {0};
    std::atomic<uint64_t> scannedDirectories_ {0};
    std::atomic<uint64_t> scannedBytes_ {0};

    mutable std::mutex messageMutex_;
    std::string message_;
    bool cacheLoaded_ = false;
};

} // namespace el
