#pragma once

#include <imgui.h>

namespace el::ui {

struct FontSet
{
    ImFont* body = nullptr;
    ImFont* bodyMedium = nullptr;
    ImFont* bodySmall = nullptr;
    ImFont* heading = nullptr;
    ImFont* input = nullptr;
    ImFont* mono = nullptr;
    ImFont* monoSmall = nullptr;
    ImFont* title = nullptr;
};

class Fonts
{
public:
    static FontSet load(float scale = 1.0f);
};

} // namespace el::ui
