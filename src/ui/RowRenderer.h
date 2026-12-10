#pragma once

#include "core/Types.h"
#include "search/Query.h"
#include "ui/Fonts.h"
#include "ui/RenderUtils.h"

#include <imgui.h>

namespace el::ui {

class RowRenderer
{
public:
    explicit RowRenderer(const FontSet& fonts)
        : fonts_(fonts)
    {
    }

    void draw(ImDrawList* drawList, const FileRecord& record, const Query& query,
              const ResultColumns& columns, ImVec2 origin, float maxSizeLog) const;

private:
    void drawTypeBadge(ImDrawList* drawList, const FileRecord& record, ImVec2 topLeft) const;
    void drawNameCell(ImDrawList* drawList, const FileRecord& record, const Query& query,
                      ImVec2 position, float maxWidth) const;
    void drawSizeCell(ImDrawList* drawList, const FileRecord& record, float right,
                      float centerY, float maxSizeLog) const;
    void drawModifiedCell(ImDrawList* drawList, const FileRecord& record, float right,
                          float centerY) const;

    const FontSet& fonts_;
};

} // namespace el::ui
