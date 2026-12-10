#pragma once

#include "core/Config.h"
#include "index/IndexService.h"
#include "ui/Fonts.h"

#include <chrono>
#include <functional>
#include <string>

namespace el::ui {

class SettingsDialog
{
public:
    using StatusHandler = std::function<void(const std::string&)>;

    void open(const Config& config);
    bool render(Config& config, IndexService& index, const FontSet& fonts,
                const StatusHandler& setStatus);

    bool visible() const { return visible_; }

private:
    struct Snapshot
    {
        int maxResults = 50000;
        int debounceMs = 140;
        int watchLimit = 50000;
        bool autoSearch = true;
        bool monitor = true;
        bool cache = true;
        std::string roots;
        std::string names;
        std::string paths;

        bool operator==(const Snapshot& other) const
        {
            return maxResults == other.maxResults && debounceMs == other.debounceMs &&
                   watchLimit == other.watchLimit && autoSearch == other.autoSearch &&
                   monitor == other.monitor && cache == other.cache && roots == other.roots &&
                   names == other.names && paths == other.paths;
        }
        bool operator!=(const Snapshot& other) const { return !(*this == other); }
    };

    bool apply(Config& config, IndexService& index, const StatusHandler& setStatus);
    Snapshot snapshot() const;
    void showToast(const std::string& message);

    bool visible_ = false;
    Snapshot initial_;
    std::string toastMessage_;
    std::chrono::steady_clock::time_point toastUntil_;
    std::string validationMessage_;
    char rootsBuffer_[4096] = "";
    char excludeNamesBuffer_[2048] = "";
    char excludePathsBuffer_[2048] = "";
    int maxResults_ = 50000;
    int debounceMs_ = 140;
    int watchLimit_ = 50000;
    bool autoSearch_ = true;
    bool monitor_ = true;
    bool cache_ = true;
};

} // namespace el::ui
