#include "ui/RowRenderer.h"

#include "platform/Platform.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include <vector>

namespace el::ui {
namespace {
constexpr float kRowHeight = 32.0f;
}

void RowRenderer::draw(ImDrawList* drawList, const FileRecord& record, const Query& query,
                       const ResultColumns& columns, ImVec2 origin, float maxSizeLog) const
{
    const float centerY = origin.y + kRowHeight * 0.5f;
    const float typeX = origin.x;
    const float nameX = typeX + columns.type + columns.gap;
    const float pathX = nameX + columns.name + columns.gap;
    const float sizeX = pathX + columns.path + columns.gap;
    const float sizeRight = sizeX + columns.size;
    const float modifiedRight = sizeRight + columns.gap + columns.modified;

    drawTypeBadge(drawList, record, ImVec2(typeX, origin.y + 8.0f));
    drawNameCell(drawList, record, query,
                 ImVec2(nameX, centerY - fonts_.body->FontSize * 0.5f + 1.0f),
                 columns.name - 6.0f);

    const std::string path = render::displayPath(record);
    render::drawClippedText(drawList, fonts_.monoSmall, fonts_.monoSmall->FontSize,
                            ImVec2(pathX, centerY - fonts_.monoSmall->FontSize * 0.5f + 1.0f),
                            columns.path - 6.0f, Theme::dim(), path);

    drawSizeCell(drawList, record, sizeRight, centerY, maxSizeLog);
    drawModifiedCell(drawList, record, modifiedRight, centerY);
}

void RowRenderer::drawTypeBadge(ImDrawList* drawList, const FileRecord& record,
                                ImVec2 topLeft) const
{
    std::string label;
    ImU32 color = Theme::mutedText();
    if (record.isDirectory())
    {
        label = "DIR";
        color = Theme::dim();
    }
    else if (record.isSymlink())
    {
        label = "LNK";
        color = Theme::dim();
    }
    else
    {
        label = render::upperAscii(record.extension());
        if (label.empty())
            label = "FILE";
        if (label.size() > 4)
            label.resize(4);
        const std::string_view ext = record.lowerExtension();
        if (render::isCodeExtension(ext))
            color = Theme::code();
        else if (render::isDocumentExtension(ext))
            color = Theme::document();
        else
            color = Theme::mutedText();
    }

    const float size = fonts_.monoSmall->FontSize;
    const float width = render::textWidth(fonts_.monoSmall, size, label) + 10.0f;
    const float height = 16.0f;
    drawList->AddRect(topLeft, ImVec2(topLeft.x + width, topLeft.y + height), color, 3.0f, 0, 1.0f);
    drawList->AddText(fonts_.monoSmall, size,
                      ImVec2(topLeft.x + 5.0f, topLeft.y + (height - size) * 0.5f + 0.5f), color,
                      label.c_str());
}

void RowRenderer::drawNameCell(ImDrawList* drawList, const FileRecord& record, const Query& query,
                               ImVec2 position, float maxWidth) const
{
    const std::string_view display = record.name();
    const std::string_view lower = record.lowerName();
    std::vector<uint8_t> mask(display.size(), 0);
    bool highlighted = false;

    for (const auto& alternative : query.alternatives)
    {
        for (const auto& term : alternative)
        {
            if (term.negated || term.regex || term.wildcard || term.text.empty())
                continue;
            if (term.field != QueryField::Any && term.field != QueryField::Name)
                continue;
            const std::string_view haystack = term.caseSensitive ? display : lower;
            size_t positionInText = 0;
            while (positionInText < haystack.size() &&
                   (positionInText = haystack.find(term.text, positionInText)) !=
                       std::string_view::npos)
            {
                const size_t end = std::min(haystack.size(), positionInText + term.text.size());
                for (size_t i = positionInText; i < end; ++i)
                    mask[i] = 1;
                highlighted = true;
                positionInText = end > positionInText ? end : positionInText + 1;
            }
        }
    }

    if (!highlighted)
    {
        render::drawClippedText(drawList, fonts_.body, fonts_.body->FontSize, position, maxWidth,
                                Theme::text(), display);
        return;
    }

    const float totalWidth = render::textWidth(fonts_.body, fonts_.body->FontSize, display);
    size_t visible = display.size();
    if (totalWidth > maxWidth)
    {
        const float ellipsisWidth = render::textWidth(fonts_.body, fonts_.body->FontSize, "...");
        while (visible > 0)
        {
            const float candidate = render::textWidth(fonts_.body, fonts_.body->FontSize,
                                                      display.substr(0, visible));
            if (candidate + ellipsisWidth <= maxWidth)
                break;
            --visible;
        }
        while (visible > 0 && (static_cast<unsigned char>(display[visible]) & 0xC0) == 0x80)
            --visible;
    }

    float x = position.x;
    size_t i = 0;
    while (i < visible)
    {
        const bool hit = mask[i] != 0;
        size_t end = i + 1;
        while (end < visible && (mask[end] != 0) == hit)
            ++end;
        const std::string_view segment = display.substr(i, end - i);
        const float segmentWidth = render::textWidth(fonts_.body, fonts_.body->FontSize, segment);
        const ImU32 color = hit ? Theme::accent() : Theme::text();
        drawList->AddText(fonts_.body, fonts_.body->FontSize, ImVec2(x, position.y), color,
                          segment.data(), segment.data() + segment.size());
        if (hit)
        {
            const float underlineY = position.y + fonts_.body->FontSize - 1.5f;
            drawList->AddLine(ImVec2(x, underlineY), ImVec2(x + segmentWidth, underlineY),
                              Theme::accent(), 1.0f);
        }
        x += segmentWidth;
        i = end;
    }

    if (visible < display.size())
        drawList->AddText(fonts_.body, fonts_.body->FontSize, ImVec2(x, position.y),
                          Theme::mutedText(), "...");
}

void RowRenderer::drawSizeCell(ImDrawList* drawList, const FileRecord& record, float right,
                               float centerY, float maxSizeLog) const
{
    if (record.isDirectory())
    {
        render::drawRightAligned(drawList, fonts_.monoSmall, fonts_.monoSmall->FontSize, right,
                                 centerY, Theme::dim(), "-");
        return;
    }

    const std::string sizeText = platform::formatBytes(record.size);
    render::drawRightAligned(drawList, fonts_.monoSmall, fonts_.monoSmall->FontSize, right - 38.0f,
                             centerY, Theme::mutedText(), sizeText);

    const float trackWidth = 32.0f;
    const float trackHeight = 4.0f;
    const ImVec2 trackMin(right - trackWidth, centerY - trackHeight * 0.5f);
    const ImVec2 trackMax(right, centerY + trackHeight * 0.5f);
    drawList->AddRectFilled(trackMin, trackMax, Theme::track(), 2.0f);

    double ratio = 0.0;
    if (maxSizeLog > 0.0f)
        ratio = std::log1p(static_cast<double>(record.size)) / maxSizeLog;
    ratio = std::clamp(ratio, record.size > 0 ? 0.06 : 0.0, 1.0);
    if (ratio > 0.0)
    {
        drawList->AddRectFilled(trackMin,
                                ImVec2(trackMin.x + trackWidth * static_cast<float>(ratio),
                                       trackMax.y),
                                Theme::dim(), 2.0f);
    }
}

void RowRenderer::drawModifiedCell(ImDrawList* drawList, const FileRecord& record, float right,
                                   float centerY) const
{
    render::drawRightAligned(drawList, fonts_.monoSmall, fonts_.monoSmall->FontSize, right, centerY,
                             Theme::mutedText(), render::relativeTime(record.modified));
}

} // namespace el::ui
