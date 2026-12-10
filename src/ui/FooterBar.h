#pragma once

#include "index/IndexService.h"
#include "ui/Fonts.h"

#include <imgui.h>

namespace el::ui {

class FooterBar
{
public:
    explicit FooterBar(const FontSet& fonts)
        : fonts_(fonts)
    {
    }

    void render(ImVec2 origin, float width, const IndexService::Status& status,
                size_t rootCount);

    static constexpr float height() { return 40.0f; }

private:
    void drawKbd(ImDrawList* drawList, float& x, float centerY, const char* key);
    void drawHint(ImDrawList* drawList, float& x, float centerY, const char* text);
    void drawHints(ImDrawList* drawList, float right, float centerY);

    const FontSet& fonts_;
};

} // namespace el::ui
