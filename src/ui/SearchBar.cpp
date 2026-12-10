#include "ui/SearchBar.h"

#include "core/Config.h"
#include "platform/Platform.h"
#include "ui/RenderUtils.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cfloat>

namespace el::ui {
namespace {

constexpr float kCardPadding = 18.0f;
constexpr ImU32 kTransparent = IM_COL32(0, 0, 0, 0);
constexpr ImU32 kAccentSoft = IM_COL32(255, 181, 71, 34);
constexpr ImU32 kAccentHover = IM_COL32(255, 181, 71, 58);

} // namespace

SearchBar::SearchBar(Config& config, const FontSet& fonts)
    : config_(config)
    , fonts_(fonts)
{
}

void SearchBar::renderTop(ImVec2 origin, float width, const SearchResponse& response,
                          const IndexService::Status& status, char* buffer, size_t capacity,
                          bool& focus, const SubmitHandler& onSubmit)
{
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float centerY = origin.y + topHeight() * 0.5f;
    drawList->AddLine(ImVec2(origin.x, origin.y + topHeight()),
                      ImVec2(origin.x + width, origin.y + topHeight()), Theme::borderSoft());

    const ImVec2 iconCenter(origin.x + 22.0f, centerY);
    drawList->AddCircle(iconCenter, 7.0f, Theme::mutedText(), 20, 1.6f);
    drawList->AddLine(ImVec2(iconCenter.x + 5.0f, iconCenter.y + 5.0f),
                      ImVec2(iconCenter.x + 10.0f, iconCenter.y + 10.0f), Theme::mutedText(), 1.6f);

    const std::string counter = platform::formatCount(response.totalMatches) + " / " +
                                platform::formatCount(status.records) + " · " +
                                (response.scanned > 0 ? platform::formatDuration(response.elapsedUs)
                                                      : std::string("-"));
    const float counterWidth = render::textWidth(fonts_.mono, fonts_.mono->FontSize, counter);
    const float inputLeft = origin.x + 42.0f;
    const float inputRight = origin.x + width - kCardPadding - counterWidth - 16.0f;
    const float inputWidth = std::max(80.0f, inputRight - inputLeft);

    ImGui::SetCursorScreenPos(ImVec2(inputLeft, centerY - (fonts_.input->FontSize + 12.0f) * 0.5f));
    ImGui::PushFont(fonts_.input);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 6.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, kTransparent);
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::text());
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, Theme::mutedText());
    ImGui::SetNextItemWidth(inputWidth);
    if (focus)
    {
        ImGui::SetKeyboardFocusHere(0);
        focus = false;
    }
    const bool submitted = ImGui::InputTextWithHint(
        "##search", "Search files and folders...", buffer, capacity,
        ImGuiInputTextFlags_EnterReturnsTrue);
    const bool edited = ImGui::IsItemEdited();
    const bool active = ImGui::IsItemActive();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(2);
    ImGui::PopFont();

    if (active)
        drawList->AddLine(ImVec2(inputLeft, origin.y + topHeight() - 1.0f),
                          ImVec2(inputLeft + inputWidth, origin.y + topHeight() - 1.0f),
                          Theme::accent(), 1.5f);

    if (submitted)
        onSubmit(true);
    else if (edited && config_.autoSearch)
        onSubmit(false);

    render::drawRightAligned(drawList, fonts_.mono, fonts_.mono->FontSize,
                             origin.x + width - kCardPadding, centerY, Theme::mutedText(), counter);
}

void SearchBar::renderToolbar(ImVec2 origin, float width, const IndexService::Status& status,
                              const std::string& message, bool messageActive,
                              const ActionHandler& onRescan, const ActionHandler& onSettings,
                              const SubmitHandler& onSubmit)
{
    ImGui::SetCursorScreenPos(ImVec2(origin.x + kCardPadding, origin.y + 6.0f));

    if (drawChip("path", config_.matchPath, "Match the whole path, not only the filename"))
    {
        config_.matchPath = !config_.matchPath;
        onSubmit(true);
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (drawChip("Aa", config_.caseSensitive, "Case sensitive"))
    {
        config_.caseSensitive = !config_.caseSensitive;
        onSubmit(true);
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (drawChip(".*", config_.regex, "Regular expression"))
    {
        config_.regex = !config_.regex;
        onSubmit(true);
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (drawChip("ww", config_.wholeWord, "Whole words only"))
    {
        config_.wholeWord = !config_.wholeWord;
        onSubmit(true);
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (drawChip("auto", config_.autoSearch, "Search while typing"))
        config_.autoSearch = !config_.autoSearch;

    const float right = origin.x + width - kCardPadding;
    const float settingsWidth = render::textWidth(fonts_.monoSmall, fonts_.monoSmall->FontSize,
                                                  "Settings") + 18.0f;
    const float rescanWidth = render::textWidth(fonts_.monoSmall, fonts_.monoSmall->FontSize,
                                                "Rescan") + 18.0f;

    ImGui::SetCursorScreenPos(ImVec2(right - settingsWidth, origin.y + 6.0f));
    if (drawAction("Settings", "Index roots, exclusions and limits") && onSettings)
        onSettings();
    ImGui::SetCursorScreenPos(ImVec2(right - settingsWidth - rescanWidth - 6.0f, origin.y + 6.0f));
    if (drawAction("Rescan", "Rebuild the index (Ctrl+R)") && onRescan)
        onRescan();

    std::string text = message;
    ImU32 color = Theme::mutedText();
    if (messageActive)
    {
        color = Theme::accent();
    }
    else if (status.scanning)
    {
        text = "indexing " + platform::formatCount(status.scannedRecords) + " files";
        color = Theme::accent();
    }
    else if (!status.monitorActive)
    {
        text = "monitor off";
        color = Theme::warning();
    }

    if (!text.empty())
    {
        const float messageRight = right - settingsWidth - rescanWidth - 18.0f;
        const float messageWidth = render::textWidth(fonts_.monoSmall, fonts_.monoSmall->FontSize,
                                                     text);
        render::drawClippedText(ImGui::GetWindowDrawList(), fonts_.monoSmall,
                                fonts_.monoSmall->FontSize,
                                ImVec2(messageRight - std::min(messageWidth, 340.0f),
                                       origin.y + 13.0f),
                                340.0f, color, text);
    }
}

bool SearchBar::drawChip(const char* label, bool active, const char* tooltip)
{
    ImGui::PushFont(fonts_.monoSmall);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 4.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, active ? kAccentSoft : Theme::surface());
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active ? kAccentHover : Theme::surfaceHover());
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kAccentHover);
    ImGui::PushStyleColor(ImGuiCol_Text, active ? Theme::accent() : Theme::mutedText());
    const bool clicked = ImGui::Button(label, ImVec2(0.0f, 26.0f));
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    ImGui::GetWindowDrawList()->AddRect(min, max, active ? Theme::accent() : Theme::border(),
                                        6.0f, 0, 1.0f);
    if (tooltip && ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tooltip);
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);
    ImGui::PopFont();
    return clicked;
}

bool SearchBar::drawAction(const char* label, const char* tooltip)
{
    ImGui::PushFont(fonts_.monoSmall);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, Theme::surface());
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Theme::surfaceHover());
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::mutedText());
    const bool clicked = ImGui::Button(label, ImVec2(0.0f, 26.0f));
    if (tooltip && ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tooltip);
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();
    ImGui::PopFont();
    return clicked;
}

} // namespace el::ui
