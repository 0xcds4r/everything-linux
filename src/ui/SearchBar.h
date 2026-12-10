#pragma once

#include "core/Types.h"
#include "index/IndexService.h"
#include "ui/Fonts.h"

#include <functional>
#include <string>

namespace el {
class Config;
}

namespace el::ui {

class SearchBar
{
public:
    using SubmitHandler = std::function<void(bool immediate)>;
    using ActionHandler = std::function<void()>;

    SearchBar(Config& config, const FontSet& fonts);

    void renderTop(ImVec2 origin, float width, const SearchResponse& response,
                   const IndexService::Status& status, char* buffer, size_t capacity,
                   bool& focus, const SubmitHandler& onSubmit);

    void renderToolbar(ImVec2 origin, float width, const IndexService::Status& status,
                       const std::string& message, bool messageActive,
                       const ActionHandler& onRescan, const ActionHandler& onSettings,
                       const SubmitHandler& onSubmit);

    static constexpr float topHeight() { return 58.0f; }
    static constexpr float toolbarHeight() { return 38.0f; }

private:
    bool drawChip(const char* label, bool active, const char* tooltip);
    bool drawAction(const char* label, const char* tooltip);

    Config& config_;
    const FontSet& fonts_;
};

} // namespace el::ui
