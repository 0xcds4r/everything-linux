#pragma once

#include "app/SearchController.h"
#include "index/IndexService.h"
#include "ui/Fonts.h"
#include "ui/FooterBar.h"
#include "ui/Interface.h"
#include "ui/ResultTable.h"
#include "ui/SearchBar.h"
#include "ui/SettingsDialog.h"

#include <GLFW/glfw3.h>
#include <chrono>
#include <string>

namespace el::ui {

class SearchView : public Interface
{
public:
    SearchView(SearchController& search, IndexService& index, Config& config, GLFWwindow* window);

    void render() override;

private:
    void handleShortcuts();
    void syncOptions();
    void submitSearch(bool immediate);
    void pollResults();
    void refreshIfScanFinished();

    void renderShell();
    void openSelected(bool reveal);
    void copySelected(bool folder);
    void setStatus(const std::string& message);
    void openSettings();

    SearchController& search_;
    IndexService& index_;
    Config& config_;
    GLFWwindow* window_;
    FontSet fonts_;

    SearchBar searchBar_;
    ResultTable table_;
    FooterBar footer_;
    SettingsDialog settings_;

    char searchBuffer_[2048] = "";
    QueryOptions options_;
    SearchResponse response_;
    Query query_;
    bool hasResponse_ = false;
    bool wasScanning_ = false;
    bool focusSearch_ = true;
    std::chrono::steady_clock::time_point lastLiveRefresh_;
    int selected_ = -1;
    int contextRow_ = -1;
    float maxSizeLog_ = 1.0f;

    std::string submittedText_;
    std::string statusMessage_;
    std::chrono::steady_clock::time_point statusDeadline_;
};

} // namespace el::ui
