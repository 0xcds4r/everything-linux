#include "ui/FooterBar.h"

#include "platform/Platform.h"
#include "ui/RenderUtils.h"
#include "ui/Theme.h"

#include <string>

namespace el::ui {
namespace {
constexpr float kCardPadding = 18.0f;
}

void FooterBar::render(ImVec2 origin, float width, const IndexService::Status& status,
                       size_t rootCount)
{
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddLine(ImVec2(origin.x, origin.y), ImVec2(origin.x + width, origin.y),
                      Theme::borderSoft());

    const float centerY = origin.y + height() * 0.5f;
    const ImU32 dotColor = status.monitorActive ? Theme::success() : Theme::warning();
    drawList->AddCircleFilled(ImVec2(origin.x + kCardPadding + 4.0f, centerY), 3.5f, dotColor);

    std::string footerText;
    if (status.scanning)
        footerText = "indexing · " + platform::formatCount(status.scannedRecords) + " files · " +
                     platform::formatCount(status.scannedDirectories) + " dirs";
    else
    {
        footerText = "index fresh · " + std::to_string(rootCount) + " roots";
        if (!status.monitorActive)
            footerText += " · monitor off";
    }
    drawList->AddText(fonts_.monoSmall, fonts_.monoSmall->FontSize,
                      ImVec2(origin.x + kCardPadding + 14.0f,
                             centerY - fonts_.monoSmall->FontSize * 0.5f),
                      Theme::mutedText(), footerText.c_str());

    if (width > 720.0f)
        drawHints(drawList, origin.x + width - kCardPadding, centerY);
}

void FooterBar::drawKbd(ImDrawList* drawList, float& x, float centerY, const char* key)
{
    const float size = fonts_.monoSmall->FontSize;
    const float width = render::textWidth(fonts_.monoSmall, size, key) + 10.0f;
    const float height = 18.0f;
    x -= width;
    const ImVec2 min(x, centerY - height * 0.5f);
    const ImVec2 max(x + width, centerY + height * 0.5f);
    drawList->AddRect(min, max, Theme::border(), 4.0f, 0, 1.0f);
    drawList->AddText(fonts_.monoSmall, size, ImVec2(x + 5.0f, centerY - size * 0.5f + 0.5f),
                      Theme::text(), key);
}

void FooterBar::drawHint(ImDrawList* drawList, float& x, float centerY, const char* text)
{
    const float width = render::textWidth(fonts_.monoSmall, fonts_.monoSmall->FontSize, text);
    x -= width;
    drawList->AddText(fonts_.monoSmall, fonts_.monoSmall->FontSize,
                      ImVec2(x, centerY - fonts_.monoSmall->FontSize * 0.5f), Theme::mutedText(),
                      text);
}

void FooterBar::drawHints(ImDrawList* drawList, float right, float centerY)
{
    float x = right;
    auto pair = [&](const char* key, const char* hint) {
        drawHint(drawList, x, centerY, hint);
        x -= 4.0f;
        drawKbd(drawList, x, centerY, key);
        x -= 12.0f;
    };
    pair("Ctrl R", "rescan");
    pair("Ctrl C", "path");
    pair("Ctrl Enter", "folder");
    pair("Enter", "open");
}

} // namespace el::ui
