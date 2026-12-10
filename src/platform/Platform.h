#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace el::platform {

std::string homeDirectory();
std::string configDirectory();
std::string cacheDirectory();
std::string currentDirectory();
std::string joinPath(std::string_view base, std::string_view leaf);
std::string parentPath(std::string_view path);
std::string expandHome(std::string_view path);
bool ensureDirectory(const std::string& path);
bool isDirectory(const std::string& path);
bool isRegularFile(const std::string& path);
uint64_t fileSize(const std::string& path);

// Launches the desktop handler for a path. When `reveal` is true the parent
// folder is opened instead. Returns false only when spawning failed.
bool openPath(const std::string& path, bool reveal);

std::string formatBytes(uint64_t bytes);
std::string formatTimestamp(int64_t unixSeconds);
std::string formatCount(uint64_t value);
std::string formatDuration(uint64_t microseconds);

} // namespace el::platform
