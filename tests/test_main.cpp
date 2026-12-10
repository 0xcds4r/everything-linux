#include "core/Config.h"
#include "core/Types.h"
#include "index/IndexDatabase.h"
#include "index/VolumeScanner.h"
#include "search/Matcher.h"
#include "search/QueryParser.h"
#include "search/SearchEngine.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace el;

namespace {

int checks = 0;
int failures = 0;

void check(bool condition, const char* expression, int line)
{
    ++checks;
    if (!condition)
    {
        ++failures;
        std::fprintf(stderr, "FAIL line %d: %s\n", line, expression);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

FileRecord record(const std::string& path, uint64_t size = 10,
                  int64_t modified = nowUnixSeconds(),
                  EntryKind kind = EntryKind::Regular)
{
    return FileRecord(path, size, modified, kind);
}

Query parse(const std::string& text, bool matchPath = false, bool caseSensitive = false)
{
    QueryOptions options;
    options.matchPath = matchPath;
    options.caseSensitive = caseSensitive;
    return QueryParser::parse(text, options);
}

fs::path tempRoot()
{
    const fs::path root =
        fs::temp_directory_path() / ("everything-linux-tests-" + std::to_string(::getpid()));
    fs::remove_all(root);
    fs::create_directories(root);
    return root;
}

void testFileRecord()
{
    FileRecord value = record("/home/user/archive.tar.gz", 42, 100, EntryKind::Regular);
    CHECK(value.name() == "archive.tar.gz");
    CHECK(value.lowerName() == "archive.tar.gz");
    CHECK(value.lowerExtension() == "gz");
    CHECK(value.parentPath() == "/home/user");
    CHECK(value.isFile());
    CHECK(!value.isDirectory());

    FileRecord directory = record("/tmp/Dir", 0, 0, EntryKind::Directory);
    CHECK(directory.extension().empty());
    CHECK(directory.isDirectory());

    FileRecord symlink = record("/tmp/link", 0, 0, EntryKind::Symlink);
    CHECK(symlink.isSymlink());
    CHECK(FileRecord::toLowerAscii("HeLLo") == "hello");
}

void testMatcher()
{
    CHECK(matcher::wildcardMatch("*.conf", "nginx.conf", false));
    CHECK(matcher::wildcardMatch("*.conf", "NGINX.CONF", false));
    CHECK(!matcher::wildcardMatch("*.conf", "nginx.conf.bak", false));
    CHECK(matcher::contains("Hello World", "world", false));
    CHECK(!matcher::contains("Hello World", "world", true));
    CHECK(matcher::wholeWordContains("a conf b", "conf", false));
    CHECK(!matcher::wholeWordContains("a config b", "conf", false));

    matcher::NumericCondition size;
    CHECK(matcher::parseSizeCondition(">1m", size));
    CHECK(size.matches(2 * 1024 * 1024));
    CHECK(!size.matches(1024 * 1024));

    matcher::NumericCondition range;
    CHECK(matcher::parseSizeCondition("1k..2k", range));
    CHECK(range.matches(1500));
    CHECK(!range.matches(2500));

    matcher::NumericCondition date;
    CHECK(matcher::parseDateCondition("2024-01-01", date));
    struct tm day {};
    day.tm_year = 2024 - 1900;
    day.tm_mon = 0;
    day.tm_mday = 1;
    day.tm_hour = 12;
    day.tm_isdst = -1;
    CHECK(date.matches(static_cast<int64_t>(std::mktime(&day))));
}

void testQueryParser()
{
    Query query = parse("conf");
    CHECK(query.valid);
    CHECK(query.matches(record("/etc/nginx/nginx.conf")));
    CHECK(!query.matches(record("/etc/nginx/nginx.py")));

    query = parse("CONF", false, true);
    CHECK(!query.matches(record("/etc/nginx.conf")));
    CHECK(parse("case: conf").matches(record("/etc/nginx.conf")));
    CHECK(!parse("case: conf").matches(record("/etc/CONF")));

    query = parse("ext:cpp;h");
    CHECK(query.matches(record("/src/main.cpp")));
    CHECK(query.matches(record("/src/main.h")));
    CHECK(!query.matches(record("/src/main.py")));

    query = parse("folder:");
    CHECK(query.matches(record("/tmp/dir", 0, 0, EntryKind::Directory)));
    CHECK(!query.matches(record("/tmp/file")));

    query = parse("file: size:>1m");
    CHECK(query.matches(record("/tmp/big", 2 * 1024 * 1024)));
    CHECK(!query.matches(record("/tmp/small", 100)));

    query = parse("!foo conf");
    CHECK(query.matches(record("/etc/nginx.conf")));
    CHECK(!query.matches(record("/tmp/foo.conf")));

    query = parse("conf | nginx");
    CHECK(query.matches(record("/tmp/conf")));
    CHECK(query.matches(record("/tmp/nginx")));
    CHECK(!query.matches(record("/tmp/other")));

    query = parse("path:/etc size:>1k");
    CHECK(query.matches(record("/etc/big", 2048)));
    CHECK(!query.matches(record("/var/big", 2048)));

    query = parse("*.conf");
    CHECK(query.matches(record("/etc/nginx.conf")));
    CHECK(!query.matches(record("/etc/nginx.conf.bak")));

    query = parse("ww: conf");
    CHECK(query.matches(record("/etc/conf")));
    CHECK(!query.matches(record("/etc/config")));

    query = parse("regex: ^a.*\\.cpp$");
    CHECK(query.valid);
    CHECK(query.matches(record("/src/abc.cpp")));
    CHECK(!query.matches(record("/src/abc.py")));

    query = parse("regex: [");
    CHECK(!query.valid);
    CHECK(!query.error.empty());

    query = parse("dm:today");
    CHECK(query.matches(record("/tmp/now")));

    query = parse("\"two words\"");
    CHECK(query.matches(record("/tmp/two words.txt")));
    CHECK(!query.matches(record("/tmp/two.txt")));

    query = parse("count:2");
    CHECK(query.limit == 2);
}

void testSearchEngine()
{
    std::vector<FileRecord> records = {
        record("/etc/a.conf", 100),
        record("/etc/b.conf", 300),
        record("/etc/c.txt", 200),
        record("/etc/d.conf", 200),
    };

    Query query = parse("conf");
    SearchResponse response = SearchEngine::execute(records, query, 10, SortKey::Size,
                                                    SortOrder::Descending);
    CHECK(response.totalMatches == 3);
    CHECK(response.records.size() == 3);
    CHECK(response.records[0].size == 300);
    CHECK(response.records[1].size == 200);
    CHECK(response.records[2].size == 100);
    CHECK(!response.truncated);

    response = SearchEngine::execute(records, query, 2, SortKey::Name, SortOrder::Ascending);
    CHECK(response.totalMatches == 3);
    CHECK(response.records.size() == 2);
    CHECK(response.truncated);
    CHECK(response.records[0].name() == "a.conf");

    Query limited = parse("conf count:1");
    response = SearchEngine::execute(records, limited, 10, SortKey::Size, SortOrder::Ascending);
    CHECK(response.records.size() == 1);
    CHECK(response.truncated);

    Query invalid = parse("regex: [");
    response = SearchEngine::execute(records, invalid, 10, SortKey::Name, SortOrder::Ascending);
    CHECK(response.totalMatches == 0);
    CHECK(response.records.empty());
}

void testIndexDatabase()
{
    const fs::path root = tempRoot();
    const fs::path cache = root / "index.bin";
    {
        IndexDatabase database;
        std::vector<FileRecord> batch = {
            record("/tmp/a.conf", 10),
            record("/tmp/b.txt", 20),
            record("/tmp/dir", 0, 0, EntryKind::Directory),
        };
        database.appendBatch(std::move(batch));
        CHECK(database.size() == 3);
        CHECK(database.stats().files == 2);
        CHECK(database.stats().directories == 1);
        CHECK(database.contains("/tmp/a.conf"));

        database.upsert(record("/tmp/a.conf", 999));
        CHECK(database.stats().totalBytes == 1019);
        CHECK(database.save(cache.string()));

        IndexDatabase loaded;
        CHECK(loaded.load(cache.string()) == 3);
        CHECK(loaded.contains("/tmp/a.conf"));
        CHECK(loaded.stats().files == 2);
        CHECK(loaded.remove("/tmp/b.txt"));
        CHECK(loaded.size() == 2);
        CHECK(loaded.removeUnder("/tmp"));
        CHECK(loaded.size() == 0);
    }
    fs::remove_all(root);
}

void testVolumeScanner()
{
    const fs::path root = tempRoot();
    fs::create_directories(root / "sub");
    fs::create_directories(root / "excluded");
    std::ofstream(root / "a.cpp") << "int main() {}\n";
    std::ofstream(root / "b.txt") << "text\n";
    std::ofstream(root / "sub" / "c.md") << "# doc\n";
    std::ofstream(root / "excluded" / "d.cpp") << "skip\n";
    std::ofstream(root / "skiptemp.tmp") << "skip\n";

    ExclusionRules exclusions;
    exclusions.addNamePattern("skip*");
    exclusions.addPathPrefix((root / "excluded").string());

    std::mutex mutex;
    std::vector<FileRecord> found;
    std::atomic<bool> finished {false};

    ScanCallbacks callbacks;
    callbacks.onBatch = [&](std::vector<FileRecord>&& batch) {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& item : batch)
            found.push_back(std::move(item));
    };
    callbacks.onProgress = [&](const ScanProgress& progress) {
        if (progress.finished)
            finished.store(true);
    };
    callbacks.isCancelled = [] { return false; };

    VolumeScanner scanner;
    scanner.scan({root.string()}, exclusions, std::move(callbacks));

    CHECK(finished.load());
    bool hasCpp = false;
    bool hasMd = false;
    bool hasExcluded = false;
    bool hasSkipped = false;
    for (const auto& item : found)
    {
        const std::string path = item.path;
        if (path == (root / "a.cpp").string())
            hasCpp = true;
        if (path == (root / "sub" / "c.md").string())
            hasMd = true;
        if (path == (root / "excluded" / "d.cpp").string())
            hasExcluded = true;
        if (path == (root / "skiptemp.tmp").string())
            hasSkipped = true;
    }
    CHECK(hasCpp);
    CHECK(hasMd);
    CHECK(!hasExcluded);
    CHECK(!hasSkipped);
    fs::remove_all(root);
}

void testConfig()
{
    Config config;
    std::string command = ">> max_results_count: 1234";
    CHECK(config.applySearchCommand(command));
    CHECK(config.maxResults == 1234);
    CHECK(command.empty());

    std::string sort = ">> sort: size";
    CHECK(config.applySearchCommand(sort));
    CHECK(config.sortKey == SortKey::Size);

    std::string order = ">> descending";
    CHECK(config.applySearchCommand(order));
    CHECK(config.sortOrder == SortOrder::Descending);

    std::string add = ">> add_root: /srv/data";
    CHECK(config.applySearchCommand(add));
    bool hasRoot = false;
    for (const auto& root : config.roots)
        hasRoot = hasRoot || root == "/srv/data";
    CHECK(hasRoot);

    std::string unknown = ">> unknown_command";
    CHECK(config.applySearchCommand(unknown));
    CHECK(!config.lastError().empty());

    std::vector<std::string> arguments = {
        "everything", "-s", "needle", "-path", "/tmp", "-regex", "-case", "-sort", "modified",
        "-descending"};
    std::vector<char*> argv;
    for (auto& argument : arguments)
        argv.push_back(argument.data());
    CHECK(config.applyCommandLine(static_cast<int>(argv.size()), argv.data()));
    CHECK(config.initialQuery == "needle");
    CHECK(config.regex);
    CHECK(config.caseSensitive);
    CHECK(config.sortKey == SortKey::Modified);
    CHECK(config.sortOrder == SortOrder::Descending);

    const fs::path root = tempRoot();
    const fs::path configFile = root / "config.ini";
    config.roots = {"/home", "/etc"};
    config.exclusions.addNamePattern("*.tmp");
    config.exclusions.addPathPrefix("/proc");
    config.maxResults = 777;
    config.debounceMs = 55;
    config.monitorWatchLimit = 12345;
    CHECK(config.save(configFile.string()));

    Config loaded;
    CHECK(loaded.load(configFile.string()));
    CHECK(loaded.roots.size() == 2);
    CHECK(loaded.maxResults == 777);
    CHECK(loaded.debounceMs == 55);
    CHECK(loaded.monitorWatchLimit == 12345);
    CHECK(loaded.exclusions.excludes("/proc/1", "1"));
    fs::remove_all(root);
}

} // namespace

int main()
{
    testFileRecord();
    testMatcher();
    testQueryParser();
    testSearchEngine();
    testIndexDatabase();
    testVolumeScanner();
    testConfig();

    std::printf("%d checks, %d failure%s\n", checks, failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
