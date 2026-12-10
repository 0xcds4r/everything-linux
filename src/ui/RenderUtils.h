#pragma once

#include "core/Types.h"

#include <imgui.h>
#include <string>
#include <string_view>

namespace el::ui {

struct ResultColumns
{
    float left = 0.0f;
    float right = 0.0f;
    float type = 64.0f;
    float name = 0.0f;
    float path = 0.0f;
    float size = 110.0f;
    float modified = 88.0f;
    float gap = 16.0f;
};

namespace render {

float textWidth(ImFont* font, float size, std::string_view text);
void drawClippedText(ImDrawList* drawList, ImFont* font, float size, ImVec2 position,
                     float maxWidth, ImU32 color, std::string_view text);
void drawRightAligned(ImDrawList* drawList, ImFont* font, float size, float right, float centerY,
                      ImU32 color, std::string_view text);

std::string upperAscii(std::string_view value);
std::string relativeTime(int64_t timestamp);
std::string displayPath(const FileRecord& record);
bool isCodeExtension(std::string_view extension);
bool isDocumentExtension(std::string_view extension);

} // namespace render
} // namespace el::ui
