#include "index/IndexService.h"

#include "core/Logger.h"
#include "platform/Platform.h"

#include <cstdio>
#include <sys/stat.h>

namespace el {
namespace {

EntryKind kindFromMode(mode_t mode)
{
    if (S_ISDIR(mode))
        return EntryKind::Directory;
    if (S_ISLNK(mode))
        return EntryKind::Symlink;
    if (S_ISREG(mode))
        return EntryKind::Regular;
    return EntryKind::Other;
}

std::string nameOf(const std::string& path)
{
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

} // namespace

IndexService::IndexService(Config& config)
    : config_(config)
{
}

IndexService::~IndexService()
{
    shutdown();
}

void IndexService::initialize()
{
    if (scanThread_.joinable())
        return;
    stop_.store(false, std::memory_order_relaxed);
    setMessage("Loading index...");
    scanThread_ = std::thread(&IndexService::scanThreadMain, this, config_.reindex);
}

void IndexService::startScan(bool clearDatabase)
{
    if (scanning_.load(std::memory_order_relaxed))
    {
        rescanRequested_.store(true, std::memory_order_relaxed);
        return;
    }
    if (scanThread_.joinable())
        scanThread_.join();
    stop_.store(false, std::memory_order_relaxed);
    rescanRequested_.store(false, std::memory_order_relaxed);
    if (clearDatabase)
        cacheLoaded_ = false;
    setMessage(clearDatabase ? "Rebuilding index..." : "Refreshing index...");
    scanThread_ = std::thread(&IndexService::scanThreadMain, this, clearDatabase);
}

void IndexService::scanThreadMain(bool clearDatabase)
{
    scanning_.store(true, std::memory_order_relaxed);

    if (clearDatabase)
    {
        database_.clear();
        cacheLoaded_ = true;
    }
    else if (!cacheLoaded_ && config_.useDatabase)
    {
        database_.load(config_.databasePath);
        cacheLoaded_ = true;
    }
    if (stop_.load(std::memory_order_relaxed))
    {
        scanning_.store(false, std::memory_order_relaxed);
        return;
    }

    startMonitor();
    setMessage("Scanning filesystem...");

    scannedRecords_.store(0, std::memory_order_relaxed);
    scannedDirectories_.store(0, std::memory_order_relaxed);
    scannedBytes_.store(0, std::memory_order_relaxed);

    ScanCallbacks callbacks;
    callbacks.onBatch = [this](std::vector<FileRecord>&& batch) {
        database_.appendBatch(std::move(batch));
    };
    callbacks.onProgress = [this](const ScanProgress& progress) {
        scannedRecords_.store(progress.records, std::memory_order_relaxed);
        scannedDirectories_.store(progress.directories, std::memory_order_relaxed);
        scannedBytes_.store(progress.bytes, std::memory_order_relaxed);
    };
    callbacks.isCancelled = [this] {
        return stop_.load(std::memory_order_relaxed);
    };

    scanner_.scan(config_.roots, config_.exclusions, std::move(callbacks));

    if (!stop_.load(std::memory_order_relaxed))
    {
        if (config_.useDatabase && database_.save(config_.databasePath))
            Logger::info("Index cache saved: ", config_.databasePath);
        setMessage("Ready");
    }
    scanning_.store(false, std::memory_order_relaxed);
}

void IndexService::startMonitor()
{
    if (!config_.enableMonitor || monitor_.isRunning())
        return;
    const bool started = monitor_.start(
        config_.roots,
        config_.exclusions,
        config_.monitorWatchLimit,
        [this](std::vector<FileChange>&& changes) { applyChanges(std::move(changes)); },
        [this] {
            Logger::warn("Live monitor requested a full rescan");
            rescanRequested_.store(true, std::memory_order_relaxed);
        });
    if (!started)
        Logger::warn("Live filesystem monitoring is unavailable");
}

void IndexService::applyChanges(std::vector<FileChange>&& changes)
{
    std::vector<FileRecord> upserts;
    upserts.reserve(changes.size());

    for (auto& change : changes)
    {
        if (change.path.empty())
            continue;
        if (config_.exclusions.excludes(change.path, nameOf(change.path)))
            continue;

        if (change.type == ChangeType::Removed)
        {
            if (change.kind == EntryKind::Directory)
                database_.removeUnder(change.path);
            else
                database_.remove(change.path);
            continue;
        }

        struct stat st {};
        if (::lstat(change.path.c_str(), &st) != 0)
        {
            if (change.kind == EntryKind::Directory)
                database_.removeUnder(change.path);
            else
                database_.remove(change.path);
            continue;
        }

        const EntryKind kind = kindFromMode(st.st_mode);
        const uint64_t size = kind == EntryKind::Regular ? static_cast<uint64_t>(st.st_size) : 0;
        upserts.emplace_back(change.path, size, st.st_mtime, kind);
    }

    if (!upserts.empty())
        database_.appendBatch(std::move(upserts));
}

void IndexService::tick()
{
    if (config_.consumeClearCacheRequest())
    {
        std::remove(config_.databasePath.c_str());
        startScan(true);
        return;
    }
    if (config_.consumeReindexRequest())
    {
        startScan(true);
        return;
    }
    if (rescanRequested_.load(std::memory_order_relaxed) &&
        !scanning_.load(std::memory_order_relaxed))
    {
        rescanRequested_.store(false, std::memory_order_relaxed);
        startScan(true);
    }
}

void IndexService::restart()
{
    shutdown();
    cacheLoaded_ = false;
    stop_.store(false, std::memory_order_relaxed);
    initialize();
}

void IndexService::shutdown()
{
    stop_.store(true, std::memory_order_relaxed);
    scanner_.cancel();
    monitor_.stop();
    if (scanThread_.joinable())
        scanThread_.join();
    if (config_.useDatabase && database_.size() > 0)
        database_.save(config_.databasePath);
    setMessage("Stopped");
}

IndexService::Status IndexService::status() const
{
    Status value;
    const IndexStats stats = database_.stats();
    value.records = stats.records;
    value.files = stats.files;
    value.directories = stats.directories;
    value.totalBytes = stats.totalBytes;
    value.scannedRecords = scannedRecords_.load(std::memory_order_relaxed);
    value.scannedDirectories = scannedDirectories_.load(std::memory_order_relaxed);
    value.scanning = scanning_.load(std::memory_order_relaxed);
    value.monitorActive = monitor_.isRunning();

    if (value.scanning)
        value.phase = Phase::Scanning;
    else if (value.records > 0)
        value.phase = Phase::Ready;
    else
        value.phase = Phase::Idle;

    std::lock_guard<std::mutex> lock(messageMutex_);
    value.message = message_;
    return value;
}

void IndexService::setMessage(const std::string& message)
{
    std::lock_guard<std::mutex> lock(messageMutex_);
    message_ = message;
}

} // namespace el
