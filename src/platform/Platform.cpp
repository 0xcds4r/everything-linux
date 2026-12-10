#include "platform/Platform.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace el::platform {
namespace {

std::string envOr(const char* name, const std::string& fallback)
{
    const char* value = std::getenv(name);
    return value && *value ? std::string(value) : fallback;
}

} // namespace

std::string homeDirectory()
{
    return envOr("HOME", "/");
}

std::string configDirectory()
{
    return joinPath(envOr("XDG_CONFIG_HOME", joinPath(homeDirectory(), ".config")), "everything-linux");
}

std::string cacheDirectory()
{
    return joinPath(envOr("XDG_CACHE_HOME", joinPath(homeDirectory(), ".cache")), "everything-linux");
}

std::string currentDirectory()
{
    char buffer[4096];
    if (::getcwd(buffer, sizeof(buffer)))
        return std::string(buffer);
    return ".";
}

std::string joinPath(std::string_view base, std::string_view leaf)
{
    if (base.empty())
        return std::string(leaf);
    std::string out(base);
    if (out.back() != '/')
        out.push_back('/');
    out.append(leaf);
    return out;
}

std::string parentPath(std::string_view path)
{
    if (path.empty())
        return {};
    size_t end = path.size();
    while (end > 1 && path[end - 1] == '/')
        --end;
    const size_t slash = path.substr(0, end).find_last_of('/');
    if (slash == std::string_view::npos)
        return ".";
    if (slash == 0)
        return "/";
    return std::string(path.substr(0, slash));
}

std::string expandHome(std::string_view path)
{
    if (path.empty() || path.front() != '~')
        return std::string(path);
    if (path.size() == 1)
        return homeDirectory();
    if (path[1] != '/')
        return std::string(path);
    return homeDirectory() + std::string(path.substr(1));
}

bool ensureDirectory(const std::string& path)
{
    if (path.empty())
        return false;
    struct stat st {};
    if (::stat(path.c_str(), &st) == 0)
        return S_ISDIR(st.st_mode);

    const std::string parent = parentPath(path);
    if (!parent.empty() && parent != path && !ensureDirectory(parent))
        return false;
    return ::mkdir(path.c_str(), 0755) == 0 || errno == EEXIST;
}

bool isDirectory(const std::string& path)
{
    struct stat st {};
    return ::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool isRegularFile(const std::string& path)
{
    struct stat st {};
    return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

uint64_t fileSize(const std::string& path)
{
    struct stat st {};
    return ::stat(path.c_str(), &st) == 0 ? static_cast<uint64_t>(st.st_size) : 0;
}

bool openPath(const std::string& path, bool reveal)
{
    const std::string target = reveal ? parentPath(path) : path;
    if (target.empty())
        return false;

    const pid_t pid = ::fork();
    if (pid < 0)
        return false;
    if (pid == 0)
    {
        // Detach from the UI so xdg-open cannot keep the app as its parent.
        if (::fork() == 0)
        {
            ::setsid();
            ::execlp("xdg-open", "xdg-open", target.c_str(), static_cast<char*>(nullptr));
            ::execlp("gio", "gio", "open", target.c_str(), static_cast<char*>(nullptr));
        }
        ::_exit(0);
    }
    int status = 0;
    ::waitpid(pid, &status, 0);
    return true;
}

std::string formatBytes(uint64_t bytes)
{
    static const char* units[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB"};
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 5)
    {
        value /= 1024.0;
        ++unit;
    }
    char buffer[64];
    if (unit == 0)
        std::snprintf(buffer, sizeof(buffer), "%llu B", static_cast<unsigned long long>(bytes));
    else
        std::snprintf(buffer, sizeof(buffer), "%.1f %s", value, units[unit]);
    return buffer;
}

std::string formatTimestamp(int64_t unixSeconds)
{
    if (unixSeconds <= 0)
        return "-";
    std::time_t value = static_cast<std::time_t>(unixSeconds);
    std::tm tm {};
    ::localtime_r(&value, &tm);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &tm);
    return buffer;
}

std::string formatCount(uint64_t value)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%llu", static_cast<unsigned long long>(value));
    std::string digits(buffer);
    std::string out;
    out.reserve(digits.size() + digits.size() / 3);
    const size_t lead = digits.size() % 3;
    for (size_t i = 0; i < digits.size(); ++i)
    {
        if (i > 0 && (i - lead) % 3 == 0)
            out.push_back(' ');
        out.push_back(digits[i]);
    }
    return out;
}

std::string formatDuration(uint64_t microseconds)
{
    char buffer[32];
    if (microseconds < 1000)
        std::snprintf(buffer, sizeof(buffer), "%llu us", static_cast<unsigned long long>(microseconds));
    else if (microseconds < 1000000)
        std::snprintf(buffer, sizeof(buffer), "%.1f ms", static_cast<double>(microseconds) / 1000.0);
    else
        std::snprintf(buffer, sizeof(buffer), "%.2f s", static_cast<double>(microseconds) / 1000000.0);
    return buffer;
}

} // namespace el::platform
