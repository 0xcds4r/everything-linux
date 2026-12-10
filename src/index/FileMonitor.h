#pragma once

#include "core/Config.h"
#include "core/Types.h"

#include <sys/inotify.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace el {

class FileMonitor
{
public:
    using ChangeHandler = std::function<void(std::vector<FileChange>&&)>;
    using OverflowHandler = std::function<void()>;

    ~FileMonitor();

    bool start(const std::vector<std::string>& roots,
               const ExclusionRules& exclusions,
               size_t watchLimit,
               ChangeHandler onChange,
               OverflowHandler onOverflow);
    void stop();
    bool isRunning() const { return running_.load(std::memory_order_relaxed); }
    void addRoot(const std::string& root);

private:
    void loop();
    void addWatchRecursive(const std::string& root);
    void removeWatchesUnder(const std::string& path);
    void handleEvent(const inotify_event& event);
    void flushPending();
    void emit(ChangeType type, std::string path, EntryKind kind);
    static EntryKind kindOf(const std::string& path);

    int fd_ = -1;
    std::thread thread_;
    std::atomic<bool> running_ {false};
    mutable std::mutex mutex_;
    std::unordered_map<int, std::string> watches_;
    std::unordered_map<uint32_t, std::string> moves_;
    std::vector<FileChange> pending_;
    ExclusionRules exclusions_;
    ChangeHandler onChange_;
    OverflowHandler onOverflow_;
    std::vector<std::string> roots_;
    size_t watchLimit_ = 50000;
    bool watchLimitWarned_ = false;
};

} // namespace el
