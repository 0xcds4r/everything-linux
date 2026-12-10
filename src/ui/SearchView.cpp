#include "ui/SearchView.h"

#include "platform/Platform.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace el::ui {
namespace {

constexpr float kOuterPadding = 24.0f;
constexpr float kMaxCardWidth = 1180.0f;

} // namespace

SearchView::SearchView(SearchController& search, IndexService& index, Config& config,
                       GLFWwindow* window)
    : search_(search)
    , index_(index)
    , config_(config)
    , window_(window)
    , fonts_(Fonts::load())
    , searchBar_(config, fonts_)
    , table_(fonts_)
    , footer_(fonts_)
{
    lastLiveRefresh_ = std::chrono::steady_clock::now();
    syncOptions();
    if (!config_.initialQuery.empty())
    {
        std::snprintf(searchBuffer_, sizeof(searchBuffer_), "%s", config_.initialQuery.c_str());
        submittedText_ = config_.initialQuery;
        search_.submit(submittedText_, options_, true);
    }
    else
    {
        search_.submit(std::string(), options_, true);
    }
}

void SearchView::render()
{
    index_.tick();
    handleShortcuts();
    pollResults();
    refreshIfScanFinished();
    renderShell();
}

void SearchView::handleShortcuts()
{
    ImGuiIO& io = ImGui::GetIO();
    const bool textActive = io.WantTextInput;

    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_L, false))
        focusSearch_ = true;
    if ((io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_R, false)) ||
        ImGui::IsKeyPressed(ImGuiKey_F5, false))
        index_.requestRescan();

    const bool keyboardNavigation = !textActive && !settings_.visible();
    if (keyboardNavigation)
    {
        const int count = static_cast<int>(response_.records.size());
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C, false) && selected_ >= 0)
            copySelected(false);
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, true) && count > 0)
        {
            selected_ = std::min(selected_ + 1, count - 1);
            table_.scrollToSelection();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, true) && count > 0)
        {
            selected_ = std::max(selected_ - 1, 0);
            table_.scrollToSelection();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown, true) && count > 0)
        {
            selected_ = std::min(selected_ + 10, count - 1);
            table_.scrollToSelection();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp, true) && count > 0)
        {
            selected_ = std::max(selected_ - 10, 0);
            table_.scrollToSelection();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Home, false) && count > 0)
        {
            selected_ = 0;
            table_.scrollToSelection();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_End, false) && count > 0)
        {
            selected_ = count - 1;
            table_.scrollToSelection();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && selected_ >= 0)
            openSelected(io.KeyCtrl);
        if (ImGui::IsKeyPressed(ImGuiKey_Slash, false))
            focusSearch_ = true;
    }

    if (!settings_.visible() && ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
        searchBuffer_[0] != '\0')
    {
        searchBuffer_[0] = '\0';
        submitSearch(true);
    }
}

void SearchView::pollResults()
{
    SearchResponse response;
    Query query;
    if (!search_.poll(response, query))
        return;

    response_ = std::move(response);
    query_ = std::move(query);
    hasResponse_ = true;

    const int count = static_cast<int>(response_.records.size());
    if (count == 0)
        selected_ = -1;
    else
        selected_ = std::clamp(selected_ < 0 ? 0 : selected_, 0, count - 1);

    float maxLog = 1.0f;
    for (const auto& record : response_.records)
    {
        if (record.isFile())
            maxLog = std::max(maxLog, static_cast<float>(std::log1p(static_cast<double>(record.size))));
    }
    maxSizeLog_ = maxLog;
}

void SearchView::refreshIfScanFinished()
{
    const bool scanning = index_.isScanning();
    const auto now = std::chrono::steady_clock::now();
    if (scanning)
    {
        // Show the growing index while it is being built instead of leaving the
        // UI on the "indexing" placeholder until the very end.
        if (now - lastLiveRefresh_ >= std::chrono::milliseconds(500))
        {
            lastLiveRefresh_ = now;
            submitSearch(true);
        }
    }
    else if (wasScanning_ && !scanning)
    {
        submitSearch(true);
        setStatus("Index refreshed");
    }
    wasScanning_ = scanning;
}

void SearchView::syncOptions()
{
    options_.matchPath = config_.matchPath;
    options_.caseSensitive = config_.caseSensitive;
    options_.regex = config_.regex;
    options_.wholeWord = config_.wholeWord;
    options_.limit = config_.maxResults;
}

void SearchView::submitSearch(bool immediate)
{
    std::string text(searchBuffer_);
    const std::string previous = submittedText_;

    if (config_.applySearchCommand(text))
    {
        if (text.empty() || text.rfind(">>", 0) == 0)
            text = previous;
        std::snprintf(searchBuffer_, sizeof(searchBuffer_), "%s", text.c_str());
        setStatus(config_.lastError().empty() ? "Command applied" : config_.lastError());
    }

    syncOptions();
    search_.submit(text, options_, immediate);
    submittedText_ = text;
}

void SearchView::renderShell()
{
    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 display = io.DisplaySize;

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(display);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##root", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(ImVec2(0.0f, 0.0f), display, Theme::background());

    const float outer = display.y < 560.0f ? 12.0f : kOuterPadding;
    const float cardWidth = std::min(display.x - outer * 2.0f, kMaxCardWidth);
    const float cardHeight = display.y - outer * 2.0f;
    const ImVec2 cardMin((display.x - cardWidth) * 0.5f, (display.y - cardHeight) * 0.5f);
    const ImVec2 cardMax(cardMin.x + cardWidth, cardMin.y + cardHeight);

    drawList->AddRectFilled(cardMin, cardMax, Theme::panel(), 10.0f);
    drawList->AddRect(cardMin, cardMax, Theme::border(), 10.0f, 0, 1.0f);

    const float innerWidth = cardWidth - 2.0f;
    const ImVec2 innerOrigin(cardMin.x + 1.0f, cardMin.y + 1.0f);
    const IndexService::Status status = index_.status();
    const bool messageActive = std::chrono::steady_clock::now() < statusDeadline_;

    float y = innerOrigin.y;
    searchBar_.renderTop(innerOrigin, innerWidth, response_, status, searchBuffer_,
                         sizeof(searchBuffer_), focusSearch_,
                         [this](bool immediate) { submitSearch(immediate); });
    y += SearchBar::topHeight();

    searchBar_.renderToolbar(ImVec2(innerOrigin.x, y), innerWidth, status, statusMessage_,
                             messageActive, [this] { index_.requestRescan(); },
                             [this] { openSettings(); },
                             [this](bool immediate) { submitSearch(immediate); });
    y += SearchBar::toolbarHeight();

    const float footerTop = cardMax.y - 1.0f - FooterBar::height();
    const float bodyHeight = std::max(40.0f, footerTop - y);

    ResultTableContext context {response_, query_, fonts_, config_, selected_, contextRow_};
    context.maxSizeLog = maxSizeLog_;
    context.scanning = status.scanning;
    context.scannedRecords = status.scannedRecords;
    context.submittedText = submittedText_;
    context.onOpen = [this](int index, bool reveal) {
        selected_ = index;
        openSelected(reveal);
    };
    context.onCopy = [this](int index, bool folder) {
        selected_ = index;
        copySelected(folder);
    };
    context.onSort = [this](SortKey key, SortOrder order) {
        search_.setSort(key, order);
        selected_ = 0;
    };

    table_.render(context, ImVec2(innerOrigin.x, y), innerWidth, bodyHeight);
    footer_.render(ImVec2(innerOrigin.x, footerTop), innerWidth, status, config_.roots.size());

    if (settings_.render(config_, index_, fonts_,
                         [this](const std::string& message) { setStatus(message); }))
        submitSearch(true);

    ImGui::End();
    ImGui::PopStyleVar(2);
}

void SearchView::openSelected(bool reveal)
{
    if (selected_ < 0 || selected_ >= static_cast<int>(response_.records.size()))
        return;
    const FileRecord& record = response_.records[selected_];
    if (!platform::openPath(record.path, reveal))
        setStatus("Could not open path");
}

void SearchView::copySelected(bool folder)
{
    if (selected_ < 0 || selected_ >= static_cast<int>(response_.records.size()))
        return;
    const FileRecord& record = response_.records[selected_];
    const std::string value = folder ? std::string(record.parentPath()) : record.path;
    glfwSetClipboardString(window_, value.c_str());
    setStatus(folder ? "Folder path copied" : "Path copied");
}

void SearchView::setStatus(const std::string& message)
{
    statusMessage_ = message;
    statusDeadline_ = std::chrono::steady_clock::now() + std::chrono::seconds(2);
}

void SearchView::openSettings()
{
    settings_.open(config_);
}

} // namespace el::ui
