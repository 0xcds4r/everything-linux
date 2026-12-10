#pragma once

#include <imgui.h>

namespace el::ui {

class Theme
{
public:
    static void apply();

    static ImU32 background();
    static ImU32 panel();
    static ImU32 surface();
    static ImU32 surfaceHover();
    static ImU32 border();
    static ImU32 borderSoft();
    static ImU32 text();
    static ImU32 mutedText();
    static ImU32 dim();
    static ImU32 accent();
    static ImU32 accentHover();
    static ImU32 code();
    static ImU32 document();
    static ImU32 success();
    static ImU32 warning();
    static ImU32 danger();
    static ImU32 track();

    static void drawBadge(ImDrawList* drawList, ImVec2 topLeft, const char* text, ImU32 color);
    static void drawSeparatorText(const char* text);
};

} // namespace el::ui
