#pragma once

#include "core/Types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace el {

struct ExclusionRules
{
    std::vector<std::string> pathPrefixes;
    std::vector<std::string> namePatterns;

    bool excludes(const std::string& path, std::string_view name) const;
    void addPathPrefix(std::string prefix);
    void addNamePattern(std::string pattern);
    std::string pathPrefixesJoined() const;
    std::string namePatternsJoined() const;
};

class Config
{
public:
    Config();

    static std::string defaultConfigPath();
    static std::string defaultDatabasePath();

    bool load(const std::string& path = {});
    bool save(const std::string& path = {}) const;

    // Returns false when the process should abort (--help/--version handled by
    // the caller through `exitRequested`).
    bool applyCommandLine(int argc, char** argv);
    bool applySearchCommand(std::string& text);
    bool consumeReindexRequest();
    bool consumeClearCacheRequest();

    void addRoot(std::string path);
    bool removeRoot(std::string_view path);
    void resetDefaults();

    const std::string& lastError() const { return error_; }
    bool exitRequested() const { return exitRequested_; }
    bool showHelp() const { return showHelp_; }
    bool showVersion() const { return showVersion_; }

    // Search / index settings.
    std::vector<std::string> roots;
    ExclusionRules exclusions;

    bool matchPath = false;
    bool caseSensitive = false;
    bool regex = false;
    bool wholeWord = false;
    bool autoSearch = true;
    bool enableMonitor = true;
    bool useDatabase = true;
    bool reindex = false;

    uint32_t maxResults = 50000;
    uint32_t debounceMs = 140;
    uint32_t monitorWatchLimit = 50000;

    SortKey sortKey = SortKey::Name;
    SortOrder sortOrder = SortOrder::Ascending;

    std::string initialQuery;
    std::string configPath;
    std::string databasePath;

    static bool parseBool(std::string_view value, bool fallback = false);
    static std::string boolText(bool value);

private:
    bool parseLine(const std::string& line);
    void parseRoots(const std::string& value);
    void parseList(std::string_view value, std::vector<std::string>& out);
    static bool parseSortKey(std::string_view value, SortKey& out);

    std::string error_;
    bool exitRequested_ = false;
    bool showHelp_ = false;
    bool showVersion_ = false;
    bool reindexRequested_ = false;
    bool clearCacheRequested_ = false;
};

} // namespace el
