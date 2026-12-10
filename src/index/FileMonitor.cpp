#include "index/FileMonitor.h"

#include "core/Logger.h"
#include "platform/Platform.h"

#include <cerrno>
#include <cstring>
#include <filesystem>
#include <poll.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace el {
namespace {

constexpr uint32_t kWatchMask = IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO |
                                IN_ATTRIB | IN_CLOSE_WRITE | IN_DELETE_SELF |
                                IN_MOVE_SELF | IN_ONLYDIR | IN_EXCL_UNLINK;
constexpr size_t kReadBufferSize = 64 * 1024;
constexpr size_t kFlushThreshold = 512;

std::string nameOf(const std::string& path)
{
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

} // namespace

FileMonitor::~FileMonitor()
{
    stop();
}

bool FileMonitor::start(const std::vector<std::string>& roots,
                        const ExclusionRules& exclusions,
                        size_t watchLimit,
                        ChangeHandler onChange,
                        OverflowHandler onOverflow)
{
    if (running_.load(std::memory_order_relaxed))
        return true;

    fd_ = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (fd_ < 0)
    {
        Logger::error("inotify_init1 failed: ", std::strerror(errno));
        return false;
    }

    exclusions_ = exclusions;
    onChange_ = std::move(onChange);
    onOverflow_ = std::move(onOverflow);
    watchLimit_ = watchLimit == 0 ? 50000 : watchLimit;
    watchLimitWarned_ = false;
    pending_.clear();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        watches_.clear();
        moves_.clear();
        roots_ = roots;
    }

    running_.store(true, std::memory_order_relaxed);
    thread_ = std::thread(&FileMonitor::loop, this);
    return true;
}

void FileMonitor::stop()
{
    const bool wasRunning = running_.exchange(false, std::memory_order_relaxed);
    if (wasRunning)
    {
        if (thread_.joinable())
            thread_.join();
    }
    if (fd_ >= 0)
    {
        ::close(fd_);
        fd_ = -1;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    watches_.clear();
    moves_.clear();
    pending_.clear();
}

void FileMonitor::addRoot(const std::string& root)
{
    if (fd_ < 0 || !running_.load(std::memory_order_relaxed))
        return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        roots_.push_back(root);
    }
    if (platform::isDirectory(root))
        addWatchRecursive(root);
}

void FileMonitor::addWatchRecursive(const std::string& root)
{
    std::vector<std::string> stack;
    stack.push_back(root);

    while (!stack.empty() && running_.load(std::memory_order_relaxed))
    {
        const std::string current = std::move(stack.back());
        stack.pop_back();

        if (exclusions_.excludes(current, nameOf(current)))
            continue;

        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (watches_.size() >= watchLimit_)
            {
                if (!watchLimitWarned_)
                {
                    Logger::warn("inotify watch budget reached (", watchLimit_,
                                 "); remaining directories are only covered by manual rescans");
                    watchLimitWarned_ = true;
                }
                return;
            }
        }

        const int wd = ::inotify_add_watch(fd_, current.c_str(), kWatchMask);
        if (wd < 0)
        {
            if (errno == ENOSPC || errno == ENOMEM)
            {
                Logger::warn("inotify watch limit reached, live updates disabled for ", current);
                if (onOverflow_)
                    onOverflow_();
                return;
            }
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            watches_[wd] = current;
        }

        std::error_code ec;
        fs::directory_iterator it(current, fs::directory_options::skip_permission_denied, ec);
        if (ec)
            continue;
        const fs::directory_iterator end;
        for (; it != end; it.increment(ec))
        {
            if (ec)
            {
                ec.clear();
                break;
            }
            std::error_code statusError;
            const fs::file_status status = it->symlink_status(statusError);
            if (statusError || !fs::is_directory(status))
                continue;
            const std::string child = it->path().string();
            if (!exclusions_.excludes(child, it->path().filename().string()))
                stack.push_back(child);
        }
    }
}

void FileMonitor::removeWatchesUnder(const std::string& path)
{
    std::vector<int> toRemove;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = watches_.begin(); it != watches_.end();)
        {
            const std::string& watched = it->second;
            if (watched == path ||
                (watched.size() > path.size() && watched.compare(0, path.size(), path) == 0 &&
                 watched[path.size()] == '/'))
            {
                toRemove.push_back(it->first);
                it = watches_.erase(it);
            }
            else
                ++it;
        }
    }
    for (int wd : toRemove)
        ::inotify_rm_watch(fd_, wd);
}

EntryKind FileMonitor::kindOf(const std::string& path)
{
    struct stat st {};
    if (::lstat(path.c_str(), &st) != 0)
        return EntryKind::Other;
    if (S_ISDIR(st.st_mode))
        return EntryKind::Directory;
    if (S_ISLNK(st.st_mode))
        return EntryKind::Symlink;
    if (S_ISREG(st.st_mode))
        return EntryKind::Regular;
    return EntryKind::Other;
}

void FileMonitor::emit(ChangeType type, std::string path, EntryKind kind)
{
    FileChange change;
    change.type = type;
    change.path = std::move(path);
    change.kind = kind;
    pending_.push_back(std::move(change));
}

void FileMonitor::flushPending()
{
    if (pending_.empty() || !onChange_)
        return;
    std::vector<FileChange> batch = std::move(pending_);
    pending_.clear();
    onChange_(std::move(batch));
}

void FileMonitor::handleEvent(const inotify_event& event)
{
    if (event.mask & IN_Q_OVERFLOW)
    {
        Logger::warn("inotify queue overflow, requesting full rescan");
        if (onOverflow_)
            onOverflow_();
        return;
    }
    if (event.wd < 0)
        return;

    std::string base;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto found = watches_.find(event.wd);
        if (found == watches_.end())
            return;
        base = found->second;
    }

    std::string full = base;
    if (event.len > 0 && event.name[0] != '\0')
        full = platform::joinPath(base, event.name);

    if (event.mask & IN_IGNORED)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        watches_.erase(event.wd);
        return;
    }

    const bool isDirectory = (event.mask & IN_ISDIR) != 0;
    const EntryKind kind = isDirectory ? EntryKind::Directory : kindOf(full);

    if (event.mask & (IN_CREATE | IN_MOVED_TO))
    {
        if (isDirectory)
            addWatchRecursive(full);
        if (event.mask & IN_MOVED_TO)
        {
            std::lock_guard<std::mutex> lock(mutex_);
            moves_.erase(event.cookie);
        }
        emit(ChangeType::Created, full, kind);
    }
    else if (event.mask & (IN_DELETE | IN_MOVED_FROM))
    {
        if (isDirectory)
            removeWatchesUnder(full);
        if (event.mask & IN_MOVED_FROM)
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (moves_.size() > 8192)
                moves_.clear();
            moves_[event.cookie] = full;
        }
        emit(ChangeType::Removed, full, kind);
    }
    else if (event.mask & (IN_ATTRIB | IN_CLOSE_WRITE))
    {
        emit(ChangeType::Modified, full, kind);
    }
    else if (event.mask & (IN_DELETE_SELF | IN_MOVE_SELF))
    {
        removeWatchesUnder(base);
    }

    if (pending_.size() >= kFlushThreshold)
        flushPending();
}

void FileMonitor::loop()
{
    std::vector<std::string> roots;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        roots = roots_;
    }
    for (const auto& root : roots)
    {
        if (!running_.load(std::memory_order_relaxed))
            return;
        if (platform::isDirectory(root))
            addWatchRecursive(root);
    }
    size_t watchCount = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        watchCount = watches_.size();
    }
    Logger::info("File monitor active, watching ", watchCount, " directories");

    std::vector<char> buffer(kReadBufferSize);
    struct pollfd descriptor
    {
        fd_, POLLIN, 0
    };

    while (running_.load(std::memory_order_relaxed))
    {
        const int ready = ::poll(&descriptor, 1, 50);
        if (ready < 0)
        {
            if (errno == EINTR)
                continue;
            Logger::error("inotify poll failed: ", std::strerror(errno));
            break;
        }
        if (ready == 0)
        {
            flushPending();
            continue;
        }
        if (!(descriptor.revents & POLLIN))
            continue;

        const ssize_t length = ::read(fd_, buffer.data(), buffer.size());
        if (length < 0)
        {
            if (errno == EAGAIN || errno == EINTR)
                continue;
            Logger::error("inotify read failed: ", std::strerror(errno));
            break;
        }
        if (length == 0)
            continue;

        ssize_t offset = 0;
        while (offset + static_cast<ssize_t>(sizeof(inotify_event)) <= length)
        {
            const auto* event = reinterpret_cast<const inotify_event*>(buffer.data() + offset);
            handleEvent(*event);
            offset += static_cast<ssize_t>(sizeof(inotify_event) + event->len);
        }
    }
    flushPending();
}

} // namespace el
