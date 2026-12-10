#include "core/Config.h"

#include "core/Logger.h"
#include "platform/Platform.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

namespace el {
namespace {

std::string trim(std::string_view value)
{
    size_t begin = 0;
    while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin])))
        ++begin;
    size_t end = value.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])))
        --end;
    return std::string(value.substr(begin, end - begin));
}

std::string lowerCopy(std::string_view value)
{
    std::string out(value);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

bool startsWith(std::string_view text, std::string_view prefix)
{
    return text.size() >= prefix.size() && text.substr(0, prefix.size()) == prefix;
}

std::string normalizePath(std::string path)
{
    path = platform::expandHome(path);
    while (path.size() > 1 && path.back() == '/')
        path.pop_back();
    return path;
}

bool globMatch(std::string_view pattern, std::string_view text)
{
    size_t p = 0, t = 0, star = std::string_view::npos, mark = 0;
    while (t < text.size())
    {
        if (p < pattern.size())
        {
            unsigned char pc = static_cast<unsigned char>(pattern[p]);
            unsigned char tc = static_cast<unsigned char>(text[t]);
            if (pc == '*')
            {
                star = p++;
                mark = t;
                continue;
            }
            if (pc == '?' || std::tolower(pc) == std::tolower(tc))
            {
                ++p;
                ++t;
                continue;
            }
        }
        if (star != std::string_view::npos)
        {
            p = star + 1;
            t = ++mark;
            continue;
        }
        return false;
    }
    while (p < pattern.size() && pattern[p] == '*')
        ++p;
    return p == pattern.size();
}

} // namespace

bool ExclusionRules::excludes(const std::string& path, std::string_view name) const
{
    for (const auto& prefix : pathPrefixes)
    {
        if (!prefix.empty() && startsWith(path, prefix))
        {
            if (path.size() == prefix.size() || path[prefix.size()] == '/')
                return true;
        }
    }
    for (const auto& pattern : namePatterns)
    {
        if (globMatch(pattern, name))
            return true;
    }
    return false;
}

void ExclusionRules::addPathPrefix(std::string prefix)
{
    prefix = normalizePath(std::move(prefix));
    if (prefix.empty())
        return;
    if (std::find(pathPrefixes.begin(), pathPrefixes.end(), prefix) == pathPrefixes.end())
        pathPrefixes.push_back(std::move(prefix));
}

void ExclusionRules::addNamePattern(std::string pattern)
{
    if (pattern.empty())
        return;
    if (std::find(namePatterns.begin(), namePatterns.end(), pattern) == namePatterns.end())
        namePatterns.push_back(std::move(pattern));
}

std::string ExclusionRules::pathPrefixesJoined() const
{
    std::string out;
    for (const auto& item : pathPrefixes)
    {
        if (!out.empty())
            out.push_back(';');
        out += item;
    }
    return out;
}

std::string ExclusionRules::namePatternsJoined() const
{
    std::string out;
    for (const auto& item : namePatterns)
    {
        if (!out.empty())
            out.push_back(';');
        out += item;
    }
    return out;
}

Config::Config()
{
    configPath = defaultConfigPath();
    databasePath = defaultDatabasePath();
    resetDefaults();
}

std::string Config::defaultConfigPath()
{
    return platform::joinPath(platform::configDirectory(), "config.ini");
}

std::string Config::defaultDatabasePath()
{
    return platform::joinPath(platform::cacheDirectory(), "index.bin");
}

void Config::resetDefaults()
{
    roots.clear();
    for (const char* root : {"/home", "/etc", "/opt", "/srv", "/media", "/mnt", "/usr", "/var"})
        roots.emplace_back(root);

    exclusions.pathPrefixes.clear();
    exclusions.namePatterns.clear();
    for (const char* prefix : {"/proc", "/sys", "/dev", "/run"})
        exclusions.addPathPrefix(prefix);
    for (const char* name : {".git", ".svn", ".hg", ".cache", "node_modules", "__pycache__", ".venv"})
        exclusions.addNamePattern(name);

    matchPath = false;
    caseSensitive = false;
    regex = false;
    wholeWord = false;
    autoSearch = true;
    enableMonitor = true;
    useDatabase = true;
    reindex = false;
    maxResults = 50000;
    debounceMs = 140;
    monitorWatchLimit = 50000;
    sortKey = SortKey::Name;
    sortOrder = SortOrder::Ascending;
    initialQuery.clear();
}

bool Config::load(const std::string& path)
{
    if (!path.empty())
        configPath = path;
    resetDefaults();

    std::ifstream file(configPath);
    if (!file)
    {
        // A missing config is not an error; defaults are authoritative.
        Logger::info("Config not found, using defaults: ", configPath);
        return true;
    }

    std::string line;
    size_t lineNumber = 0;
    while (std::getline(file, line))
    {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!parseLine(line))
            Logger::warn("Config line ", lineNumber, " ignored: ", line);
    }
    Logger::info("Loaded config: ", configPath);
    return true;
}

bool Config::parseLine(const std::string& raw)
{
    const std::string line = trim(raw);
    if (line.empty() || line.front() == '#' || line.front() == ';' || line.front() == '[')
        return true;

    const size_t eq = line.find('=');
    if (eq == std::string::npos)
        return false;

    const std::string key = lowerCopy(trim(std::string_view(line).substr(0, eq)));
    const std::string value = trim(std::string_view(line).substr(eq + 1));

    if (key == "roots")
        parseRoots(value);
    else if (key == "exclude_paths")
    {
        std::vector<std::string> items;
        parseList(value, items);
        exclusions.pathPrefixes.clear();
        for (auto& item : items)
            exclusions.addPathPrefix(std::move(item));
    }
    else if (key == "exclude_names")
    {
        std::vector<std::string> items;
        parseList(value, items);
        exclusions.namePatterns.clear();
        for (auto& item : items)
            exclusions.addNamePattern(std::move(item));
    }
    else if (key == "match_path")
        matchPath = parseBool(value, matchPath);
    else if (key == "case_sensitive")
        caseSensitive = parseBool(value, caseSensitive);
    else if (key == "regex")
        regex = parseBool(value, regex);
    else if (key == "whole_word")
        wholeWord = parseBool(value, wholeWord);
    else if (key == "auto_search")
        autoSearch = parseBool(value, autoSearch);
    else if (key == "enable_monitor")
        enableMonitor = parseBool(value, enableMonitor);
    else if (key == "use_database")
        useDatabase = parseBool(value, useDatabase);
    else if (key == "max_results")
        maxResults = static_cast<uint32_t>(std::clamp<long long>(std::atoll(value.c_str()), 100, 1000000));
    else if (key == "debounce_ms")
        debounceMs = static_cast<uint32_t>(std::clamp<long long>(std::atoll(value.c_str()), 0, 2000));
    else if (key == "monitor_watch_limit")
        monitorWatchLimit = static_cast<uint32_t>(
            std::clamp<long long>(std::atoll(value.c_str()), 0, 500000));
    else if (key == "sort")
        parseSortKey(value, sortKey);
    else if (key == "sort_order")
        sortOrder = lowerCopy(value) == "descending" ? SortOrder::Descending : SortOrder::Ascending;
    else if (key == "database")
        databasePath = normalizePath(value);
    else if (key == "initial_query")
        initialQuery = value;
    else
        return false;
    return true;
}

void Config::parseRoots(const std::string& value)
{
    std::vector<std::string> items;
    parseList(value, items);
    roots.clear();
    for (auto& item : items)
        addRoot(std::move(item));
}

void Config::parseList(std::string_view value, std::vector<std::string>& out)
{
    size_t begin = 0;
    while (begin <= value.size())
    {
        const size_t sep = value.find_first_of(";,\n", begin);
        const std::string item = trim(value.substr(begin, sep == std::string_view::npos ? value.size() - begin : sep - begin));
        if (!item.empty())
            out.push_back(item);
        if (sep == std::string_view::npos)
            break;
        begin = sep + 1;
    }
}

bool Config::save(const std::string& path) const
{
    const std::string target = path.empty() ? configPath : path;
    if (target.empty())
        return false;
    if (!platform::ensureDirectory(platform::parentPath(target)))
        return false;

    std::ofstream file(target, std::ios::trunc);
    if (!file)
        return false;

    file << "# Everything for Linux configuration\n";
    file << "[search]\n";
    file << "match_path=" << boolText(matchPath) << "\n";
    file << "case_sensitive=" << boolText(caseSensitive) << "\n";
    file << "regex=" << boolText(regex) << "\n";
    file << "whole_word=" << boolText(wholeWord) << "\n";
    file << "auto_search=" << boolText(autoSearch) << "\n";
    file << "max_results=" << maxResults << "\n";
    file << "debounce_ms=" << debounceMs << "\n";
    file << "monitor_watch_limit=" << monitorWatchLimit << "\n";
    file << "sort=";
    switch (sortKey)
    {
    case SortKey::Name: file << "name"; break;
    case SortKey::Path: file << "path"; break;
    case SortKey::Size: file << "size"; break;
    case SortKey::Modified: file << "modified"; break;
    case SortKey::Extension: file << "extension"; break;
    case SortKey::Kind: file << "kind"; break;
    }
    file << "\n";
    file << "sort_order=" << (sortOrder == SortOrder::Descending ? "descending" : "ascending") << "\n";
    file << "initial_query=" << initialQuery << "\n";

    file << "[index]\n";
    file << "roots=";
    for (size_t i = 0; i < roots.size(); ++i)
    {
        if (i)
            file << ';';
        file << roots[i];
    }
    file << "\n";
    file << "exclude_paths=" << exclusions.pathPrefixesJoined() << "\n";
    file << "exclude_names=" << exclusions.namePatternsJoined() << "\n";
    file << "enable_monitor=" << boolText(enableMonitor) << "\n";
    file << "use_database=" << boolText(useDatabase) << "\n";
    file << "[storage]\n";
    file << "database=" << databasePath << "\n";
    return true;
}

bool Config::applyCommandLine(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        auto next = [&](std::string& out) -> bool {
            if (i + 1 >= argc)
            {
                error_ = "Missing value for option " + arg;
                return false;
            }
            out = argv[++i];
            return true;
        };

        if (arg == "-h" || arg == "-help" || arg == "--help")
            showHelp_ = true;
        else if (arg == "-version" || arg == "--version")
            showVersion_ = true;
        else if (arg == "-exit" || arg == "-quit")
            exitRequested_ = true;
        else if (arg == "-config")
        {
            std::string value;
            if (!next(value))
                return false;
            if (value != configPath)
                load(value);
        }
        else if (arg == "-db")
        {
            std::string value;
            if (!next(value))
                return false;
            databasePath = normalizePath(value);
        }
        else if (arg == "-search" || arg == "-s")
        {
            if (!next(initialQuery))
                return false;
        }
        else if (arg == "-path" || arg == "-p")
        {
            std::string value;
            if (!next(value))
                return false;
            addRoot(value);
        }
        else if (arg == "-sort")
        {
            std::string value;
            if (!next(value) || !parseSortKey(value, sortKey))
                error_ = "Unknown sort key: " + value;
        }
        else if (arg == "-ascending")
            sortOrder = SortOrder::Ascending;
        else if (arg == "-descending")
            sortOrder = SortOrder::Descending;
        else if (arg == "-regex")
            regex = true;
        else if (arg == "-noregex")
            regex = false;
        else if (arg == "-case")
            caseSensitive = true;
        else if (arg == "-nocase")
            caseSensitive = false;
        else if (arg == "-ww" || arg == "-wholeword")
            wholeWord = true;
        else if (arg == "-noww" || arg == "-nowholeword")
            wholeWord = false;
        else if (arg == "-matchpath")
            matchPath = true;
        else if (arg == "-nomatchpath")
            matchPath = false;
        else if (arg == "-reindex")
            reindexRequested_ = true;
        else if (arg == "-nodb" || arg == "-read-only")
            useDatabase = false;
        else if (arg == "-verbose" || arg == "-debug")
            Logger::setVerbose(true);
        else if (arg == "-bookmark" || arg == "-filter" || arg == "-connect" || arg == "-instance")
        {
            std::string ignored;
            next(ignored); // accepted for command-line compatibility
        }
        else if (!arg.empty() && arg.front() == '-')
            Logger::warn("Unknown command line option ignored: ", arg);
    }
    return true;
}

bool Config::applySearchCommand(std::string& text)
{
    const std::string trimmed = trim(text);
    if (!startsWith(trimmed, ">>"))
        return false;

    error_.clear();
    std::string command = trim(std::string_view(trimmed).substr(2));
    const size_t colon = command.find(':');
    const std::string name = lowerCopy(trim(colon == std::string::npos ? command : std::string_view(command).substr(0, colon)));
    const std::string value = colon == std::string::npos ? std::string() : trim(std::string_view(command).substr(colon + 1));

    bool handled = true;
    if (name == "max_results_count" || name == "count" || name == "limit")
        maxResults = static_cast<uint32_t>(std::clamp<long long>(std::atoll(value.c_str()), 100, 1000000));
    else if (name == "sort")
    {
        if (!parseSortKey(value, sortKey))
        {
            error_ = "Unknown sort key: " + value;
            handled = false;
        }
    }
    else if (name == "ascending" || name == "asc")
        sortOrder = SortOrder::Ascending;
    else if (name == "descending" || name == "desc")
        sortOrder = SortOrder::Descending;
    else if (name == "regex")
        regex = value.empty() ? true : parseBool(value, true);
    else if (name == "noregex")
        regex = false;
    else if (name == "case")
        caseSensitive = value.empty() ? true : parseBool(value, true);
    else if (name == "nocase")
        caseSensitive = false;
    else if (name == "matchpath")
        matchPath = value.empty() ? true : parseBool(value, true);
    else if (name == "nomatchpath")
        matchPath = false;
    else if (name == "ww" || name == "wholeword")
        wholeWord = value.empty() ? true : parseBool(value, true);
    else if (name == "noww" || name == "nowholeword")
        wholeWord = false;
    else if (name == "autosearch")
        autoSearch = value.empty() ? true : parseBool(value, true);
    else if (name == "noautosearch")
        autoSearch = false;
    else if (name == "reindex" || name == "rescan")
        reindexRequested_ = true;
    else if (name == "clear_cache")
        clearCacheRequested_ = true;
    else if (name == "add_root")
        addRoot(value);
    else if (name == "remove_root")
        removeRoot(value);
    else if (name == "help")
    {
        error_ =
            "Commands: max_results_count: N | sort: name|path|size|modified|extension | "
            "ascending | descending | regex | case | matchpath | ww | reindex | add_root: PATH";
        handled = false;
    }
    else
    {
        error_ = "Unknown command: " + name;
        handled = false;
    }

    text = handled ? std::string() : trimmed;
    return true;
}

bool Config::consumeReindexRequest()
{
    const bool value = reindexRequested_;
    reindexRequested_ = false;
    return value;
}

bool Config::consumeClearCacheRequest()
{
    const bool value = clearCacheRequested_;
    clearCacheRequested_ = false;
    return value;
}

void Config::addRoot(std::string path)
{
    path = normalizePath(std::move(path));
    if (path.empty())
        return;
    if (std::find(roots.begin(), roots.end(), path) != roots.end())
        return;
    roots.push_back(std::move(path));
}

bool Config::removeRoot(std::string_view path)
{
    const std::string normalized = normalizePath(std::string(path));
    auto it = std::find(roots.begin(), roots.end(), normalized);
    if (it == roots.end())
        return false;
    roots.erase(it);
    return true;
}

bool Config::parseBool(std::string_view value, bool fallback)
{
    const std::string lower = lowerCopy(trim(value));
    if (lower.empty())
        return fallback;
    if (lower == "1" || lower == "true" || lower == "yes" || lower == "on")
        return true;
    if (lower == "0" || lower == "false" || lower == "no" || lower == "off")
        return false;
    return fallback;
}

std::string Config::boolText(bool value)
{
    return value ? "1" : "0";
}

bool Config::parseSortKey(std::string_view value, SortKey& out)
{
    const std::string lower = lowerCopy(trim(value));
    if (lower == "name")
        out = SortKey::Name;
    else if (lower == "path")
        out = SortKey::Path;
    else if (lower == "size")
        out = SortKey::Size;
    else if (lower == "modified" || lower == "date_modified" || lower == "dm")
        out = SortKey::Modified;
    else if (lower == "extension" || lower == "ext")
        out = SortKey::Extension;
    else if (lower == "kind" || lower == "type")
        out = SortKey::Kind;
    else
        return false;
    return true;
}

} // namespace el
