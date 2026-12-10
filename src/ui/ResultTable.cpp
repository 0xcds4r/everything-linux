#include "ui/ResultTable.h"

#include "core/Config.h"
#include "platform/Platform.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cfloat>

namespace el::ui {
namespace {

constexpr float kHeaderHeight = 32.0f;
constexpr float kRowHeight = 32.0f;
constexpr float kCardPadding = 18.0f;
constexpr ImU32 kTransparent = IM_COL32(0, 0, 0, 0);
constexpr ImU32 kRowHover = IM_COL32(30, 33, 37, 200);

} // namespace

void ResultTable::render(const ResultTableContext& context, ImVec2 origin, float width,
                         float height)
{
    const ResultColumns columns = computeColumns(origin, width);
    renderHeader(context, columns, origin);
    renderRows(context, columns, origin, width, height - kHeaderHeight);
}

ResultColumns ResultTable::computeColumns(ImVec2 origin, float width) const
{
    ResultColumns columns;
    columns.left = origin.x + kCardPadding;
    columns.right = origin.x + width - kCardPadding - 10.0f;
    columns.gap = 16.0f;
    columns.type = 64.0f;
    columns.size = 110.0f;
    columns.modified = 88.0f;
    const float fixed = columns.type + columns.size + columns.modified + columns.gap * 4.0f;
    const float stretch = std::max(200.0f, (columns.right - columns.left) - fixed);
    columns.name = stretch * 0.42f;
    columns.path = stretch * 0.58f;
    return columns;
}

void ResultTable::renderHeader(const ResultTableContext& context, const ResultColumns& columns,
                               ImVec2 origin)
{
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddLine(ImVec2(origin.x, origin.y + kHeaderHeight),
                      ImVec2(columns.right + kCardPadding + 10.0f, origin.y + kHeaderHeight),
                      Theme::borderSoft());
    const float typeX = columns.left;
    const float nameX = typeX + columns.type + columns.gap;
    const float pathX = nameX + columns.name + columns.gap;
    const float sizeX = pathX + columns.path + columns.gap;
    const float modifiedX = sizeX + columns.size + columns.gap;

    struct Header
    {
        const char* label;
        float x;
        float width;
        bool rightAligned;
        SortKey key;
    };
    const Header headers[] = {
        {"TYPE", typeX, columns.type, false, SortKey::Kind},
        {"NAME", nameX, columns.name, false, SortKey::Name},
        {"PATH", pathX, columns.path, false, SortKey::Path},
        {"SIZE", sizeX, columns.size, true, SortKey::Size},
        {"MODIFIED", modifiedX, columns.modified, true, SortKey::Modified},
    };

    for (const auto& header : headers)
    {
        ImGui::SetCursorScreenPos(ImVec2(header.x, origin.y));
        ImGui::PushID(header.label);
        ImGui::InvisibleButton("##header", ImVec2(header.width, kHeaderHeight));
        const bool hovered = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked())
        {
            SortOrder order = SortOrder::Ascending;
            if (context.config.sortKey == header.key)
                order = context.config.sortOrder == SortOrder::Ascending ? SortOrder::Descending
                                                                         : SortOrder::Ascending;
            if (context.onSort)
                context.onSort(header.key, order);
        }
        ImGui::PopID();

        std::string label = header.label;
        const bool active = context.config.sortKey == header.key;
        if (active)
            label += context.config.sortOrder == SortOrder::Ascending ? " ^" : " v";

        const float labelWidth = render::textWidth(context.fonts.monoSmall,
                                                   context.fonts.monoSmall->FontSize, label);
        const float labelX = header.rightAligned ? header.x + header.width - labelWidth : header.x;
        const ImU32 color = active ? Theme::accent() : hovered ? Theme::text() : Theme::dim();
        drawList->AddText(context.fonts.monoSmall, context.fonts.monoSmall->FontSize,
                          ImVec2(labelX,
                                 origin.y + (kHeaderHeight - context.fonts.monoSmall->FontSize) * 0.5f),
                          color, label.c_str());
    }
}

void ResultTable::renderRows(const ResultTableContext& context, const ResultColumns& columns,
                             ImVec2 origin, float width, float height)
{
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + kHeaderHeight));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(kCardPadding, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kTransparent);
    ImGui::BeginChild("##results", ImVec2(width, height), ImGuiChildFlags_None);

    const SearchResponse& response = context.response;

    if (response.records.empty())
    {
        ImGui::SetCursorPosY(height * 0.40f);
        if (!context.query.valid)
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Theme::danger()), "%s",
                               context.query.error.c_str());
        else if (context.scanning)
            ImGui::TextDisabled("Indexing filesystem... %s files so far.",
                                platform::formatCount(context.scannedRecords).c_str());
        else if (!context.submittedText.empty())
            ImGui::TextDisabled("No files match \"%s\".", context.submittedText.c_str());
        else
            ImGui::TextDisabled("Start typing to search the index.");
    }
    else
    {
        const float contentWidth = ImGui::GetContentRegionAvail().x;
        if (scrollToSelected_ && context.selected >= 0)
        {
            const float target = context.selected * kRowHeight - height * 0.5f + kRowHeight;
            ImGui::SetScrollY(std::max(0.0f, target));
            scrollToSelected_ = false;
        }

        ImGui::PushStyleColor(ImGuiCol_Header, Theme::surfaceHover());
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, kRowHover);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, Theme::surfaceHover());

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(response.records.size()), kRowHeight);
        while (clipper.Step())
        {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
            {
                ImGui::SetCursorPos(ImVec2(kCardPadding - 8.0f, i * kRowHeight));
                const ImVec2 rowOrigin = ImGui::GetCursorScreenPos();
                const ImVec2 contentOrigin(rowOrigin.x + 8.0f, rowOrigin.y);
                const bool selected = (i == context.selected);

                ImGui::PushID(i);
                const bool clicked = ImGui::Selectable(
                    "##row", selected,
                    ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_SpanAllColumns,
                    ImVec2(contentWidth + 8.0f, kRowHeight));
                const bool hovered = ImGui::IsItemHovered();
                if (clicked)
                    context.selected = i;
                if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && context.onOpen)
                    context.onOpen(i, false);
                if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                {
                    context.selected = i;
                    context.contextRow = i;
                    ImGui::OpenPopup("row_context");
                }
                ImGui::PopID();

                rowRenderer_.draw(ImGui::GetWindowDrawList(), response.records[i], context.query,
                                  columns, contentOrigin, context.maxSizeLog);
                if (selected)
                {
                    ImGui::GetWindowDrawList()->AddRectFilled(
                        ImVec2(rowOrigin.x, rowOrigin.y),
                        ImVec2(rowOrigin.x + 2.0f, rowOrigin.y + kRowHeight), Theme::accent());
                }
            }
        }
        ImGui::PopStyleColor(3);

        if (ImGui::BeginPopup("row_context"))
        {
            if (context.contextRow >= 0 &&
                context.contextRow < static_cast<int>(response.records.size()))
            {
                if (ImGui::MenuItem("Open", "Enter") && context.onOpen)
                    context.onOpen(context.contextRow, false);
                if (ImGui::MenuItem("Open folder", "Ctrl+Enter") && context.onOpen)
                    context.onOpen(context.contextRow, true);
                ImGui::Separator();
                if (ImGui::MenuItem("Copy path", "Ctrl+C") && context.onCopy)
                    context.onCopy(context.contextRow, false);
                if (ImGui::MenuItem("Copy folder path") && context.onCopy)
                    context.onCopy(context.contextRow, true);
            }
            ImGui::EndPopup();
        }
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

} // namespace el::ui
