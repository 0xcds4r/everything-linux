#include "ui/SettingsDialog.h"

#include "core/Logger.h"
#include "platform/Platform.h"
#include "ui/RenderUtils.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace el::ui {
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

std::vector<std::string> split(std::string_view value)
{
    std::vector<std::string> items;
    size_t begin = 0;
    while (begin <= value.size())
    {
        const size_t separator = value.find(';', begin);
        std::string item = trim(value.substr(begin, separator == std::string_view::npos
                                                         ? value.size() - begin
                                                         : separator - begin));
        if (!item.empty())
            items.push_back(std::move(item));
        if (separator == std::string_view::npos)
            break;
        begin = separator + 1;
    }
    return items;
}



bool toggleSwitch(const char* id, bool* value)
{
    const ImVec2 size(42.0f, 22.0f);
    ImGui::PushID(id);
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##toggle", size);
    if (clicked)
        *value = !*value;
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImU32 background = *value
                                 ? (hovered ? Theme::accentHover() : Theme::accent())
                                 : (hovered ? IM_COL32(82, 88, 98, 255) : IM_COL32(69, 74, 82, 255));
    const ImVec2 max(position.x + size.x, position.y + size.y);
    drawList->AddRectFilled(position, max, background, size.y * 0.5f);
    const float radius = size.y * 0.5f - 3.0f;
    const float centerX = *value ? max.x - size.y * 0.5f : position.x + size.y * 0.5f;
    drawList->AddCircleFilled(ImVec2(centerX, position.y + size.y * 0.5f), radius,
                              *value ? IM_COL32(23, 19, 13, 255) : IM_COL32(182, 186, 192, 255));
    ImGui::PopID();
    return clicked;
}

bool appendLine(char* buffer, size_t capacity, const std::string& line)
{
    if (!buffer || capacity == 0 || line.empty())
        return false;
    const size_t length = std::strlen(buffer);
    const size_t needed = length + (length > 0 ? 1 : 0) + line.size() + 1;
    if (needed > capacity)
        return false;
    if (length > 0)
        buffer[length] = '\n';
    std::memcpy(buffer + length + (length > 0 ? 1 : 0), line.data(), line.size());
    buffer[needed - 1] = '\0';
    return true;
}

} // namespace

void SettingsDialog::open(const Config& config)
{
    std::string roots;
    for (const auto& root : config.roots)
    {
        if (!roots.empty())
            roots.push_back('\n');
        roots += root;
    }
    std::snprintf(rootsBuffer_, sizeof(rootsBuffer_), "%s", roots.c_str());
    std::snprintf(excludeNamesBuffer_, sizeof(excludeNamesBuffer_), "%s",
                  config.exclusions.namePatternsJoined().c_str());
    std::snprintf(excludePathsBuffer_, sizeof(excludePathsBuffer_), "%s",
                  config.exclusions.pathPrefixesJoined().c_str());
    maxResults_ = static_cast<int>(config.maxResults);
    debounceMs_ = static_cast<int>(config.debounceMs);
    watchLimit_ = static_cast<int>(config.monitorWatchLimit);
    autoSearch_ = config.autoSearch;
    monitor_ = config.enableMonitor;
    cache_ = config.useDatabase;
    validationMessage_.clear();
    toastMessage_.clear();
    initial_ = snapshot();
    visible_ = true;
    ImGui::OpenPopup("Settings");
}

SettingsDialog::Snapshot SettingsDialog::snapshot() const
{
    Snapshot value;
    value.maxResults = maxResults_;
    value.debounceMs = debounceMs_;
    value.watchLimit = watchLimit_;
    value.autoSearch = autoSearch_;
    value.monitor = monitor_;
    value.cache = cache_;
    value.roots = rootsBuffer_;
    value.names = excludeNamesBuffer_;
    value.paths = excludePathsBuffer_;
    return value;
}

void SettingsDialog::showToast(const std::string& message)
{
    toastMessage_ = message;
    toastUntil_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(2400);
}

void drawSectionIcon(ImDrawList* drawList, int kind, ImVec2 position)
{
    const ImU32 color = Theme::accent();
    switch (kind)
    {
    case 0: // search
        drawList->AddCircle(ImVec2(position.x + 7.0f, position.y + 7.0f), 5.0f, color, 16, 1.4f);
        drawList->AddLine(ImVec2(position.x + 11.0f, position.y + 11.0f),
                          ImVec2(position.x + 16.0f, position.y + 16.0f), color, 1.4f);
        break;
    case 1: // index / database
        for (int i = 0; i < 3; ++i)
        {
            const float y = position.y + 3.0f + i * 5.0f;
            drawList->AddRect(ImVec2(position.x + 2.0f, y),
                              ImVec2(position.x + 16.0f, y + 3.0f), color, 1.0f, 0, 1.0f);
        }
        break;
    case 2: // folder
        drawList->AddRect(ImVec2(position.x + 2.0f, position.y + 5.0f),
                          ImVec2(position.x + 17.0f, position.y + 15.0f), color, 2.0f, 0, 1.2f);
        drawList->AddLine(ImVec2(position.x + 2.0f, position.y + 5.0f),
                          ImVec2(position.x + 8.0f, position.y + 5.0f), color, 1.2f);
        drawList->AddLine(ImVec2(position.x + 8.0f, position.y + 5.0f),
                          ImVec2(position.x + 10.0f, position.y + 7.0f), color, 1.2f);
        break;
    case 3: // exclude
        drawList->AddCircle(ImVec2(position.x + 9.0f, position.y + 9.0f), 6.5f, color, 18, 1.3f);
        drawList->AddLine(ImVec2(position.x + 4.5f, position.y + 4.5f),
                          ImVec2(position.x + 13.5f, position.y + 13.5f), color, 1.3f);
        break;
    default:
        break;
    }
}

bool SettingsDialog::render(Config& config, IndexService& index, const FontSet& fonts,
                            const StatusHandler& setStatus)
{
    if (!visible_)
        return false;

    bool applied = false;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float modalWidth = std::max(560.0f, std::min(780.0f, display.x - 20.0f));
    const float modalHeight = std::max(360.0f, std::min(900.0f, display.y - 20.0f));
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(modalWidth, modalHeight), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    if (!ImGui::BeginPopupModal("Settings", &visible_,
                                ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                    ImGuiWindowFlags_NoSavedSettings |
                                    ImGuiWindowFlags_NoScrollbar))
    {
        ImGui::PopStyleVar(3);
        return false;
    }

    const ImVec2 windowPos = ImGui::GetWindowPos();
    const ImVec2 windowSize = ImGui::GetWindowSize();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float headerHeight = 78.0f;
    const float footerHeight = 67.0f;
    const float leftPadding = 22.0f;

    const Snapshot current = snapshot();
    const bool dirty = current != initial_;

    // Header
    drawList->AddLine(ImVec2(windowPos.x, windowPos.y + headerHeight),
                      ImVec2(windowPos.x + windowSize.x, windowPos.y + headerHeight),
                      Theme::border());
    ImGui::SetCursorScreenPos(ImVec2(windowPos.x + leftPadding, windowPos.y + 16.0f));
    ImGui::PushFont(fonts.heading);
    ImGui::TextUnformatted("Settings");
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(ImVec2(windowPos.x + leftPadding, windowPos.y + 44.0f));
    ImGui::PushFont(fonts.bodySmall);
    ImGui::TextDisabled("Configure indexing, exclusions and search behavior.");
    ImGui::PopFont();

    const float closeSize = 30.0f;
    const ImVec2 closePos(windowPos.x + windowSize.x - leftPadding - closeSize,
                          windowPos.y + (headerHeight - closeSize) * 0.5f);
    ImGui::SetCursorScreenPos(closePos);
    ImGui::InvisibleButton("##close", ImVec2(closeSize, closeSize));
    const bool closeHovered = ImGui::IsItemHovered();
    if (ImGui::IsItemClicked())
    {
        visible_ = false;
        ImGui::CloseCurrentPopup();
    }
    if (closeHovered)
    {
        drawList->AddRectFilled(closePos, ImVec2(closePos.x + closeSize, closePos.y + closeSize),
                                Theme::surface(), 5.0f);
        drawList->AddRect(closePos, ImVec2(closePos.x + closeSize, closePos.y + closeSize),
                          Theme::border(), 5.0f);
    }
    const ImVec2 closeCenter(closePos.x + closeSize * 0.5f, closePos.y + closeSize * 0.5f);
    const ImU32 closeColor = closeHovered ? Theme::text() : Theme::mutedText();
    drawList->AddLine(ImVec2(closeCenter.x - 5.0f, closeCenter.y - 5.0f),
                      ImVec2(closeCenter.x + 5.0f, closeCenter.y + 5.0f), closeColor, 1.5f);
    drawList->AddLine(ImVec2(closeCenter.x + 5.0f, closeCenter.y - 5.0f),
                      ImVec2(closeCenter.x - 5.0f, closeCenter.y + 5.0f), closeColor, 1.5f);

    if (dirty)
    {
        const char* label = "UNSAVED CHANGES";
        const float labelWidth = render::textWidth(fonts.monoSmall, fonts.monoSmall->FontSize, label);
        const float labelRight = closePos.x - 16.0f;
        const float labelX = labelRight - labelWidth;
        const float centerY = closePos.y + closeSize * 0.5f;
        drawList->AddCircleFilled(ImVec2(labelX - 11.0f, centerY), 3.0f, Theme::accent());
        drawList->AddText(fonts.monoSmall, fonts.monoSmall->FontSize,
                          ImVec2(labelX, centerY - fonts.monoSmall->FontSize * 0.5f), Theme::accent(),
                          label);
    }

    // Root validation is shared by the card, Apply state and apply().
    std::vector<std::string> rootLines;
    {
        std::istringstream stream(rootsBuffer_);
        std::string line;
        while (std::getline(stream, line))
        {
            line = trim(line);
            if (!line.empty())
                rootLines.push_back(line);
        }
    }
    bool rootsValid = !rootLines.empty();
    for (const auto& line : rootLines)
    {
        if (line.empty() || line.front() != '/')
            rootsValid = false;
    }

    const float bodyHeight = std::max(120.0f, windowSize.y - headerHeight - footerHeight);
    ImGui::SetCursorScreenPos(ImVec2(windowPos.x, windowPos.y + headerHeight));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32.0f, 26.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, IM_COL32(65, 69, 77, 255));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, IM_COL32(90, 96, 107, 255));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, IM_COL32(110, 116, 128, 255));
    const bool bodyVisible = ImGui::BeginChild(
        "##settingsBody", ImVec2(windowSize.x, bodyHeight),
        ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_AlwaysVerticalScrollbar);

    if (!bodyVisible)
        Logger::warn("Settings body is not visible");
    if (bodyVisible)
    {
    const ImU32 cardBackground = IM_COL32(28, 32, 39, 255);
    auto beginCard = [&](const char* id) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20.0f, 18.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, cardBackground);
        ImGui::PushStyleColor(ImGuiCol_Border, Theme::border());
        ImGui::BeginChild(id, ImVec2(0.0f, 0.0f),
                          ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    };
    auto endCard = [&]() {
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(3);
        ImGui::Dummy(ImVec2(0.0f, 20.0f));
    };
    auto sectionHeader = [&](int icon, const char* title, const char* number, const char* desc) {
        ImDrawList* cardDraw = ImGui::GetWindowDrawList();
        const ImVec2 iconPos = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(19.0f, 16.0f));
        drawSectionIcon(cardDraw, icon, iconPos);
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::PushFont(fonts.bodyMedium);
        ImGui::TextUnformatted(title);
        ImGui::PopFont();
        ImGui::SameLine(0.0f, 0.0f);
        const float numberWidth = render::textWidth(fonts.monoSmall, fonts.monoSmall->FontSize, number);
        const float available = ImGui::GetContentRegionAvail().x;
        if (available > numberWidth)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + available - numberWidth);
        ImGui::PushFont(fonts.monoSmall);
        ImGui::TextDisabled("%s", number);
        ImGui::PopFont();
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 10.0f);
        ImGui::PushFont(fonts.bodySmall);
        ImGui::TextDisabled("%s", desc);
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0.0f, 10.0f));
    };
    auto hint = [&](const char* text) {
        ImGui::PushFont(fonts.bodySmall);
        ImGui::TextDisabled("%s", text);
        ImGui::PopFont();
    };
    auto rightAlign = [](float width) {
        const float available = ImGui::GetContentRegionAvail().x;
        if (available > width)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + available - width);
    };
    auto beginParams = [&](const char* id) -> bool {
        if (!ImGui::BeginTable(id, 2,
                               ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
        {
            Logger::warn("Settings table is not visible: ", id);
            return false;
        }
        ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("control", ImGuiTableColumnFlags_WidthFixed, 220.0f);
        return true;
    };
    auto paramRow = [&](const char* name, const char* defaultText, const char* desc,
                        auto&& control) {
        ImGui::TableNextRow(ImGuiTableRowFlags_None, 72.0f);
        if (ImGui::TableGetRowIndex() > 0)
        {
            const float lineY = ImGui::GetCursorScreenPos().y - 5.0f;
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(ImGui::GetWindowPos().x + 16.0f, lineY),
                ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - 16.0f, lineY),
                IM_COL32(255, 255, 255, 10));
        }
        ImGui::TableNextColumn();
        ImGui::PushFont(fonts.body);
        ImGui::TextUnformatted(name);
        ImGui::PopFont();
        if (defaultText && *defaultText)
        {
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::PushFont(fonts.monoSmall);
            ImGui::TextDisabled("%s", defaultText);
            ImGui::PopFont();
        }
        ImGui::PushFont(fonts.bodySmall);
        ImGui::TextDisabled("%s", desc);
        ImGui::PopFont();
        ImGui::TableNextColumn();
        control();
    };
    auto numberField = [&](const char* id, int* value, int step) {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 7.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, Theme::panel());
        ImGui::PushStyleColor(ImGuiCol_Text, Theme::code());
        ImGui::PushStyleColor(ImGuiCol_Border, Theme::border());
        ImGui::SetNextItemWidth(130.0f);
        ImGui::InputInt(id, value, step, step * 10);
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar(2);
    };

    // 01 — Search behavior
    beginCard("##searchCard");
    sectionHeader(0, "Search behavior", "01 / QUERY",
                  "Queries, live updates and search response behavior.");
    const bool searchTable = beginParams("##searchParams");
    if (searchTable)
    {
    paramRow("Max results", "DEFAULT 50 000",
             "Matches listed at once. Further matches are still counted.", [&] {
                 rightAlign(130.0f);
                 numberField("##maxResults", &maxResults_, 0);
             });
    paramRow("Auto search delay", "DEFAULT 140 ms", "Wait after the last key before running a query.",
             [&] {
                 const float groupStart = ImGui::GetCursorPosX();
                 rightAlign(205.0f);
                 const float sliderStart = ImGui::GetCursorPosX();
                 ImGui::SetNextItemWidth(145.0f);
                 ImGui::SliderInt("##debounce", &debounceMs_, 0, 600, "");
                 ImGui::SameLine(0.0f, 12.0f);
                 ImGui::PushFont(fonts.monoSmall);
                 ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Theme::code()), "%d ms",
                                    debounceMs_);
                 ImGui::PopFont();
                 ImGui::SetCursorPosX(sliderStart);
                 ImGui::PushFont(fonts.monoSmall);
                 ImGui::TextDisabled("0 ms");
                 const float rightLabelWidth = render::textWidth(
                     fonts.monoSmall, fonts.monoSmall->FontSize, "600 ms");
                 ImGui::SameLine(0.0f, 0.0f);
                 ImGui::SetCursorPosX(sliderStart + 145.0f - rightLabelWidth);
                 ImGui::TextDisabled("600 ms");
                 ImGui::PopFont();
                 (void)groupStart;
             });
    paramRow("Search while typing", "",
             "Run a debounced query after every edit instead of Enter.", [&] {
                 rightAlign(42.0f);
                 toggleSwitch("##autoSearch", &autoSearch_);
             });
    ImGui::EndTable();
    }
    endCard();

    // 02 — Indexing
    beginCard("##indexCard");
    sectionHeader(1, "Indexing", "02 / ENGINE",
                  "Filesystem monitoring and index persistence.");
    const bool indexTable = beginParams("##indexParams");
    if (indexTable)
    {
    paramRow("Live monitor", "", "Apply filesystem changes immediately using inotify.", [&] {
        rightAlign(42.0f);
        toggleSwitch("##monitor", &monitor_);
    });
    paramRow("Cache index", "", "Load the index on start and save it on exit.", [&] {
        rightAlign(42.0f);
        toggleSwitch("##cache", &cache_);
    });
    paramRow("Watch limit", "DEFAULT 50 000",
             "Maximum directories watched by inotify. Lower it if the OS limit is reached.",
             [&] {
                 rightAlign(130.0f);
                 numberField("##watchLimit", &watchLimit_, 1000);
             });
    ImGui::EndTable();
    }
    endCard();

    // 03 — Indexed roots
    beginCard("##rootsCard");
    sectionHeader(2, "Indexed roots", "03 / FILESYSTEM",
                  "Every path is scanned recursively. One absolute path per line.");
    {
        ImGui::PushFont(fonts.monoSmall);
        char countText[96];
        const int count = static_cast<int>(rootLines.size());
        std::snprintf(countText, sizeof(countText), "%d root%s configured", count,
                      count == 1 ? "" : "s");
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Theme::success()), "%s", countText);
        const char* absoluteLabel = "ABSOLUTE PATHS";
        const float labelWidth = render::textWidth(fonts.monoSmall, fonts.monoSmall->FontSize,
                                                   absoluteLabel);
        ImGui::SameLine(0.0f, 0.0f);
        const float available = ImGui::GetContentRegionAvail().x;
        if (available > labelWidth)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + available - labelWidth);
        ImGui::TextDisabled("%s", absoluteLabel);
        ImGui::PopFont();
    }
    ImGui::Spacing();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 9.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Theme::panel());
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::code());
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::border());
    ImGui::InputTextMultiline("##roots", rootsBuffer_, sizeof(rootsBuffer_), ImVec2(-1.0f, 86.0f));
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(2);
    if (!rootsValid)
    {
        ImGui::PushFont(fonts.bodySmall);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Theme::danger()),
                           rootLines.empty()
                               ? "At least one indexed root is required. Add an absolute path to continue."
                               : "Every indexed root must be an absolute path starting with /.");
        ImGui::PopFont();
    }
    else
        ImGui::Spacing();
    {
        hint("One directory per line · Recursive scan");
        const float buttonWidth = 150.0f;
        rightAlign(buttonWidth);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(11.0f, 7.0f));
        ImGui::PushStyleColor(ImGuiCol_Button, Theme::panel());
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Theme::surfaceHover());
        ImGui::PushStyleColor(ImGuiCol_Text, Theme::accent());
        ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(255, 181, 71, 64));
        if (ImGui::Button("+ Add current folder", ImVec2(buttonWidth, 31.0f)))
        {
            const std::string current = platform::currentDirectory();
            if (!appendLine(rootsBuffer_, sizeof(rootsBuffer_), current))
                showToast("Not enough space to add another root");
            else
                showToast("Current folder added");
        }
        ImGui::PopStyleColor(4);
        ImGui::PopStyleVar();
    }
    endCard();

    // 04 — Exclusions
    beginCard("##exclusionsCard");
    sectionHeader(3, "Exclusions", "04 / FILTERS", "Skip noisy folders and temporary files.");
    auto exclusionField = [&](const char* label, const char* type, const char* hintText,
                              const char* placeholder, char* buffer, size_t capacity) {
        if (ImGui::GetCursorPosY() > 0.0f)
            ImGui::Spacing();
        ImGui::PushFont(fonts.body);
        ImGui::TextUnformatted(label);
        ImGui::PopFont();
        const float typeWidth = render::textWidth(fonts.monoSmall, fonts.monoSmall->FontSize, type);
        ImGui::SameLine(0.0f, 0.0f);
        const float available = ImGui::GetContentRegionAvail().x;
        if (available > typeWidth)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + available - typeWidth);
        ImGui::PushFont(fonts.monoSmall);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Theme::document()), "%s", type);
        ImGui::PopFont();
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 9.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, Theme::panel());
        ImGui::PushStyleColor(ImGuiCol_Text, Theme::code());
        ImGui::PushStyleColor(ImGuiCol_Border, Theme::border());
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint(label, placeholder, buffer, capacity);
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar(2);
        hint(hintText);
    };
    exclusionField("Excluded names", "GLOB PATTERNS · ;",
                   "Glob patterns separated by semicolons.", ".git; node_modules; *.tmp",
                   excludeNamesBuffer_, sizeof(excludeNamesBuffer_));
    exclusionField("Excluded paths", "ABSOLUTE PREFIXES · ;",
                   "Absolute path prefixes.", "/proc; /sys; /home/me/cache",
                   excludePathsBuffer_, sizeof(excludePathsBuffer_));
    endCard();
    }

    ImGui::EndChild();
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();

    // Footer
    const float footerTop = windowPos.y + windowSize.y - footerHeight;
    drawList->AddRectFilled(ImVec2(windowPos.x, footerTop),
                            ImVec2(windowPos.x + windowSize.x, windowPos.y + windowSize.y),
                            IM_COL32(14, 15, 17, 255));
    drawList->AddLine(ImVec2(windowPos.x, footerTop),
                      ImVec2(windowPos.x + windowSize.x, footerTop), Theme::border());

    const float footerY = footerTop + (footerHeight - 32.0f) * 0.5f;
    ImGui::SetCursorScreenPos(ImVec2(windowPos.x + leftPadding, footerY));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(11.0f, 7.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, Theme::panel());
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Theme::surfaceHover());
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::text());
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::border());
    if (ImGui::Button("Rebuild index", ImVec2(140.0f, 32.0f)))
    {
        index.startScan(true);
        if (setStatus)
            setStatus("Rebuilding index");
        showToast("Full index rebuild requested");
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Scan all roots again and rebuild the in-memory index.");
    ImGui::SameLine(0.0f, 8.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::danger());
    if (ImGui::Button("Clear cache", ImVec2(120.0f, 32.0f)))
    {
        std::remove(config.databasePath.c_str());
        index.startScan(true);
        if (setStatus)
            setStatus("Cache cleared");
        showToast("Cache clear and rebuild requested");
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Delete the saved index and rebuild from scratch.");
    ImGui::PopStyleColor();
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);

    const float rightEdge = windowPos.x + windowSize.x - leftPadding;
    const float configWidth = render::textWidth(fonts.monoSmall, fonts.monoSmall->FontSize, "config.ini");
    const float cancelWidth = 96.0f;
    const float applyWidth = 100.0f;
    float rightX = rightEdge - applyWidth - 8.0f - cancelWidth - 12.0f - configWidth;
    ImGui::SetCursorScreenPos(ImVec2(rightX, footerY + 9.0f));
    ImGui::PushFont(fonts.monoSmall);
    ImGui::TextDisabled("config.ini");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", config.configPath.c_str());
    ImGui::PopFont();

    ImGui::SetCursorScreenPos(ImVec2(rightEdge - applyWidth - 8.0f - cancelWidth, footerY));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(11.0f, 7.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Theme::surface());
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::text());
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::border());
    if (ImGui::Button("Cancel", ImVec2(cancelWidth, 32.0f)))
    {
        visible_ = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);

    ImGui::SetCursorScreenPos(ImVec2(rightEdge - applyWidth, footerY));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(11.0f, 7.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::BeginDisabled(!rootsValid);
    ImGui::PushStyleColor(ImGuiCol_Button, Theme::accent());
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Theme::accentHover());
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(Theme::background()));
    ImGui::PushStyleColor(ImGuiCol_Border, Theme::accent());
    if (ImGui::Button("Apply", ImVec2(applyWidth, 32.0f)))
    {
        applied = apply(config, index, setStatus);
        if (applied)
        {
            initial_ = snapshot();
            ImGui::CloseCurrentPopup();
        }
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Save changes to %s", config.configPath.c_str());
    ImGui::PopStyleColor(4);
    ImGui::EndDisabled();
    ImGui::PopStyleVar(2);

    if (std::chrono::steady_clock::now() < toastUntil_)
    {
        const float textWidth = render::textWidth(fonts.bodySmall, fonts.bodySmall->FontSize,
                                                  toastMessage_);
        const ImVec2 toastSize(textWidth + 26.0f, 30.0f);
        const ImVec2 toastPos(windowPos.x + (windowSize.x - toastSize.x) * 0.5f,
                              footerTop - 40.0f);
        drawList->AddRectFilled(toastPos,
                                ImVec2(toastPos.x + toastSize.x, toastPos.y + toastSize.y),
                                IM_COL32(32, 38, 45, 255), 6.0f);
        drawList->AddRect(toastPos, ImVec2(toastPos.x + toastSize.x, toastPos.y + toastSize.y),
                          Theme::border(), 6.0f);
        drawList->AddText(fonts.bodySmall, fonts.bodySmall->FontSize,
                          ImVec2(toastPos.x + 13.0f, toastPos.y + 8.0f), Theme::text(),
                          toastMessage_.c_str());
    }

    ImGui::PopStyleVar(3);
    ImGui::EndPopup();
    return applied;
}

bool SettingsDialog::apply(Config& config, IndexService& index, const StatusHandler& setStatus)
{
    std::vector<std::string> roots;
    {
        std::istringstream stream(rootsBuffer_);
        std::string line;
        while (std::getline(stream, line))
        {
            line = trim(line);
            if (!line.empty())
                roots.push_back(line);
        }
    }
    if (roots.empty())
    {
        validationMessage_ = "Add at least one indexed root.";
        if (setStatus)
            setStatus("At least one root is required");
        return false;
    }
    for (const auto& root : roots)
    {
        if (root.empty() || root.front() != '/')
        {
            validationMessage_ = "Every indexed root must be an absolute path starting with /.";
            if (setStatus)
                setStatus(validationMessage_);
            return false;
        }
    }
    validationMessage_.clear();

    config.roots = std::move(roots);
    config.maxResults = static_cast<uint32_t>(std::clamp(maxResults_, 100, 1000000));
    config.debounceMs = static_cast<uint32_t>(std::clamp(debounceMs_, 0, 2000));
    config.monitorWatchLimit = static_cast<uint32_t>(std::clamp(watchLimit_, 0, 500000));
    config.autoSearch = autoSearch_;
    config.enableMonitor = monitor_;
    config.useDatabase = cache_;

    config.exclusions.namePatterns.clear();
    for (auto& item : split(excludeNamesBuffer_))
        config.exclusions.addNamePattern(std::move(item));
    config.exclusions.pathPrefixes.clear();
    for (auto& item : split(excludePathsBuffer_))
        config.exclusions.addPathPrefix(std::move(item));

    config.save();
    index.restart();
    if (setStatus)
        setStatus("Settings applied");
    return true;
}

} // namespace el::ui
